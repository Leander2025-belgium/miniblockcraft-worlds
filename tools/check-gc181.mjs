// TERRANOVA 18.1 — controle Munkbay Grand Central (treinniveau):
//  1  30 perronsporen en 15 eilandperrons staan echt in de blokken (ballast op Y, perronvloer op Y+1)
//  1  elk spoor hangt via een rijweg aan het net (continue lijn tot de rand van de wisselstraat)
//  5  elke trein volgt de rijweg naar het spoor van zijn dienst (positie in het spel = getekende rails)
//  6  rijwegvergrendeling: een hele dag (elke 5 s) staan nooit twee treinen tegelijk op elkaar rakende rijwegen
// 10  vertrekborden tonen echte ritten met het juiste spoor; elk spoor heeft echte ritten (geen ongebruikte sporen)
// 21  de vaste diensten (ICE Frankfurt, AX1, ICE Amsterdam, IC1, S1, IC2) rijden nog, op hun canonspoor
globalThis.localStorage = { getItem: () => null, setItem() {} };
const GC = await import('../js/greenisland-gc.js');
const { NET } = await import('../js/rail-green.js');
const R = await import('../js/rail.js');
const { generateTile } = await import('../js/greenisland.js');
const { B } = await import('../js/blocks.js');
R.useNet(NET);
let fail = 0; const bad = (m) => { fail++; console.log('FOUT:', m); };
const out = {};
const T = 128, tiles = new Map();
const at = (x, y, z) => { const tx = Math.floor(x / T), tz = Math.floor(z / T), k = tx + ',' + tz; if (!tiles.has(k)) tiles.set(k, generateTile(tx, tz)); const t = tiles.get(k), ly = y - t.y0; if (ly < 0 || ly >= t.H) return 0; return t.vox[((z - tz * T) * T + (x - tx * T)) * t.H + ly]; };
// 1: blokken
let okT = 0, okP = 0;
for (const tr of GC.TRACKS) { let n = 0; for (const x of [GC.PX0 + 20, GC.CX + 3, GC.PX1 - 20]) if (at(x, GC.Y, Math.round(GC.CZ + tr.o)) === B.BALLAST && !at(x, GC.Y + 1, Math.round(GC.CZ + tr.o)) && !at(x, GC.Y + 2, Math.round(GC.CZ + tr.o))) n++; if (n === 3) okT++; else bad(`spoor ${tr.n}: geen vrij spoor op Y`); }
for (const I of GC.ISLANDS) { const z = Math.round((I.o0 + I.o1) / 2 + GC.CZ); let n = 0; for (const x of [GC.PX0 + 30, GC.CX + 25, GC.PX1 - 30]) if ([B.TILE, B.LINE_WHITE, B.LINE_YELLOW].includes(at(x, GC.Y + 1, z))) n++; if (n === 3) okP++; else bad(`eiland ${I.n}: geen perronvloer`); }
out.sporen = okT; out.eilanden = okP;
// liften en trappen: liftvloer in de hal en op het perron, trap stijgt per meter één trede
let lifts = 0, stairs = 0;
for (const I of GC.ISLANDS) { const z = Math.floor((I.o0 + I.o1) / 2 + GC.CZ);
  for (const lx of [GC.CX - 150, GC.CX + 150]) if (at(lx, GC.GL, z) === B.ELEVATOR && at(lx, GC.Y + 1, z) === B.ELEVATOR) lifts++;
  for (const sx of [GC.CX - 70, GC.CX + 70]) { let ok = true; for (let u = 0; u <= GC.LIFT; u++) { const x = sx - 7 + u, fy = GC.GL + 1 + u; if (!at(x, fy, z) || at(x, fy + 1, z) || at(x, fy + 2, z)) ok = false; } if (ok) stairs++; } }
out.liften = lifts; out.trappen = stairs;
if (lifts !== 30) bad(`liften ${lifts}/30`); if (stairs !== 30) bad(`trappen ${stairs}/30`);
// fase 2b: straatniveau en metrohal
{ const GL = GC.GL; let bays = 0, tram = 0, metro = 0, shops = 0, lane = 0;
  for (const b of GC.BAYS) { const z = Math.round(GC.CZ + (b.o0 + b.o1) / 2); const x = GC.CX + GC.BUS.lane[1] + 3; if (at(x, GL + 3, z) === B.DEPARTURE_BOARD || at(x, GL + 1, z) === B.TILE) bays++; }
  for (let o = GC.O_MIN; o < GC.O_MAX; o += 7) { const x = GC.CX + (GC.BUS.lane[0] + GC.BUS.lane[1]) / 2; if (at(x, GL, Math.round(GC.CZ + o)) === B.ASPHALT || at(x, GL, Math.round(GC.CZ + o)) === B.LINE_WHITE) if (!at(x, GL + 1, Math.round(GC.CZ + o)) && !at(x, GL + 4, Math.round(GC.CZ + o))) lane++; }
  for (const t of GC.TRAM_TRACKS) { let ok = 0; for (const o of [-80, 0, 80]) { const x = Math.round(GC.CX + t.xr), z = Math.round(GC.CZ + o); if ([B.METAL, B.COBBLE].includes(at(x, GL, z)) && !at(x, GL + 1, z) && !at(x, GL + 4, z)) ok++; } if (ok === 3) tram++; }
  for (const t of GC.METRO_TRACKS) { let ok = 0; for (const xr of [-100, 40, 120]) { const x = GC.CX + xr, z = Math.round(GC.CZ + t.o); if (at(x, GC.METRO.y - 1, z) && !at(x, GC.METRO.y, z) && !at(x, GC.METRO.y + 3, z)) ok++; } if (ok === 3) metro++; }
  for (const side of [-1, 1]) for (let u = 0; u < (GC.SHOPS.xr1 - GC.SHOPS.xr0) / GC.SHOPS.unit; u++) { const x = GC.CX + GC.SHOPS.xr0 + u * GC.SHOPS.unit + 6, z = side < 0 ? GC.CZ + GC.SB.o0 + 4 : GC.CZ + GC.SB.o1 - 4; if (at(x, GL, z) === B.PLANKS) shops++; }
  // metrotrap: van de hal (GL) per trede omlaag tot het metroperron
  let stairs = 0; for (const m of GC.METRO.mids) { const z = Math.round(GC.CZ + m); let ok = true; for (let u = 0; u < GL - 1 - GC.METRO.y; u++) { const fy = GL - 1 - u; if (!at(GC.CX + u, fy, z) || at(GC.CX + u, fy + 1, z) || at(GC.CX + u, fy + 2, z)) ok = false; } if (ok) stairs++; }
  Object.assign(out, { busperrons: bays, busbaanVrij: lane, tramsporen: tram, metrosporen: metro, metrotrappen: stairs, winkels: shops });
  if (bays !== 15) bad(`busperrons ${bays}/15`); if (tram !== 10) bad(`tramsporen ${tram}/10`); if (metro !== 10) bad(`metrosporen ${metro}/10`); if (stairs !== 5) bad(`metrotrappen ${stairs}/5`); if (shops < 40) bad('winkels ' + shops);
  const A = await import('../js/greenisland.js'); const gcBus = A.BUS_LINES.filter(L => L.stations[0] && L.stations[0].name === 'Munkbay Grand Central Busstation').map(L => L.id);
  out.bussenVanafGC = gcBus.length; if (gcBus.length < 50) bad('minder dan 50 buslijnen vanaf Grand Central: ' + gcBus.length);
  // 18.2: metrolijnen stoppen in de metrohal (perron op de hal, sporen op de geplaatste railstaven), trams in het tramstation
  const mHal = [], tGC = [];
  for (const L of NET.LINES) {
    if (L.metro) { const st = L.stations.find(t => t.name === 'Munkbay-Centraal'); if (!st) continue; const p = L.at(st.s), o = Math.round(p.z - GC.CZ);
      if (GC.inMetroHall(p.x, p.z) && Math.round(p.y) === GC.METRO_RAIL_Y && GC.METRO.mids.includes(o)) {
        const off = NET.trackOffset(L, st.s); let ok = 0; for (const sd of [-1, 1]) { const z = Math.floor(p.z + sd * off); if (at(Math.floor(p.x) + 20, GC.METRO_RAIL_Y, z) && !at(Math.floor(p.x) + 20, GC.METRO_RAIL_Y + 2, z)) ok++; }
        if (ok === 2) mHal.push(L.id); else bad(`${L.id}: sporen in de metrohal niet vrij`); } }
    if (L.tram && L.gcTram) { const st = L.stations[0], p = L.at(st.s); if (GC.inStation(p.x, p.z) && Math.round(p.y) === GC.GL) tGC.push(L.id); }
  }
  out.metroDoorHal = mHal; out.tramsVanafGC = tGC;
  if (mHal.length < 5) bad('minder dan 5 metrolijnen door de metrohal: ' + mHal.join(',')); if (tGC.length < 5) bad('minder dan 5 tramlijnen vanaf het tramstation: ' + tGC.join(','));
  const sv = NET.SERVICES; for (const id of [...mHal, ...tGC]) if (!sv.some(v => v.line === id)) bad(`${id}: geen dienst`);
}
// 1: rijwegen
const LINES = NET.LINES.filter(GC.isGCLine), Y = GC.yardIndex(LINES);
let maxJump = 0, minR = 1e9; const served = new Set();
for (const r of Y.routes) {
  served.add(r.k);
  for (let i = 1; i < r.pts.length; i++) maxJump = Math.max(maxJump, Math.hypot(r.pts[i][0] - r.pts[i - 1][0], r.pts[i][1] - r.pts[i - 1][1]));
  for (let i = 2; i < r.pts.length; i += 1) { const [a, b, c] = [r.pts[i - 2], r.pts[i - 1], r.pts[i]]; const A = Math.hypot(b[0] - a[0], b[1] - a[1]), Bq = Math.hypot(c[0] - b[0], c[1] - b[1]), C = Math.hypot(c[0] - a[0], c[1] - a[1]); const ar = Math.abs((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])) / 2; if (ar > 1e-6) minR = Math.min(minR, A * Bq * C / (4 * ar)); }
}
out.rijwegen = Y.routes.length; out.grootsteSprong = +maxJump.toFixed(2); out.kleinsteBoogstraal = Math.round(minR);
if (served.size !== 30) bad(`sporen zonder rijweg: ${30 - served.size}`);
if (maxJump > 5) bad('sprong in een rijweg ' + maxJump);
// 10 + 21: ritten per spoor en vaste diensten
const perTrack = new Map();
for (const r of R.RUNS) { const L = NET.LINE[r.sv.line]; if (!GC.isGCLine(L)) continue; const k = GC.trackFor(r.sv, L.id, r.dir); if (![...r.pr.stops.map(s => s.st), r.pr.first, r.pr.last].some(st => st.name === GC.STATION)) continue; perTrack.set(k, (perTrack.get(k) || 0) + 1); }
const unused = GC.TRACKS.map(t => t.n).filter(k => !perTrack.get(k));
out.sporenMetRitten = 30 - unused.length; if (unused.length) bad('sporen zonder ritten: ' + unused.join(','));
const canon = { 'ICE-F': 1, AX1: 2, 'ICE-A': 3, IC1: 4, S1: 5, IC2: 6 };
for (const [id, k] of Object.entries(canon)) { const rs = R.RUNS.filter(r => r.sv.id === id); if (rs.length < 2) bad(`vaste dienst ${id} rijdt niet in beide richtingen`); if (!rs.some(r => R.platOf(r, GC.STATION) === k)) bad(`${id} niet op spoor ${k}`); }
const missing = NET.SERVICES.filter(sv => GC.ASSIGN[sv.id] !== undefined && !R.RUNS.some(r => r.sv.id === sv.id)).map(sv => sv.id);
if (missing.length) bad('diensten zonder plaats in de dienstregeling: ' + missing.join(','));

// 5 + 6: posities over een dag
const pos = (run, x) => { const L = run.pr.L, p = L.at(run.pr.s0 + run.dir * x); if (L.route) return p; const o = NET.trackShift(L, p, run.dir, run.sv); return o === null ? null : { x: p.x - p.tz * o, z: p.z + p.tx * o }; };
const day = (delays) => { R._noDelays(!delays);
let conflicts = 0, inYardMax = 0, checks = 0; const ex = [];
for (let now = 0; now < 86400; now += 5) {
  const act = R.activeAt(now).filter(a => GC.isGCLine(a.run.pr.L) || a.run.pr.L.route);
  const parts = [];
  for (const a of act) { const pts = []; for (let f = 0; f <= 1.0001; f += 1 / 8) { const x = a.x - f * a.run.pr.len; const p = pos(a.run, Math.max(0, x)); if (p && p.x > GC.WX0 && p.x < GC.EX1 && GC.inRegion(p.x, p.z)) pts.push(p); } if (pts.length) parts.push({ a, pts }); }
  inYardMax = Math.max(inYardMax, parts.length);
  for (let i = 0; i < parts.length; i++) for (let j = i + 1; j < parts.length; j++) { checks++;
    let hit = false; for (const p of parts[i].pts) { for (const q of parts[j].pts) if (Math.abs(p.x - q.x) < 6 && Math.abs(p.z - q.z) < 3.4) { hit = true; break; } if (hit) break; }
    if (hit) { conflicts++; if (ex.length < 5) ex.push(`${Math.round(now)} ${parts[i].a.run.sv.id}/${parts[j].a.run.sv.id}`); }
  }
}
return { inYardMax, checks, conflicts, ex }; };
const plan = day(false), live = day(true);
out.treinenTegelijkInStationMax = plan.inYardMax; out.paarControles = plan.checks; out.conflictenGepland = plan.conflicts;
out.conflictSecondenMetVertraging = live.conflicts * 5; out.voorbeeldVertraging = live.ex.slice(0, 3);
if (plan.conflicts) bad('geplande dienstregeling: treinen tegelijk op rakende rijwegen: ' + plan.ex.join('; '));
let boards = 0;
for (let now = 6 * 3600; now < 22 * 3600; now += 1800) for (const d of R.departures(GC.STATION, now, 8)) { const k = R.platOf(d.run, GC.STATION); if (!(k >= 1 && k <= 30)) bad('vertrek zonder spoor ' + d.run.sv.id); boards++; }
out.vertrekkenGetoond = boards;
console.log(JSON.stringify(out));
console.log(fail ? `Grand Central 18.1: ${fail} fout(en)` : 'Grand Central 18.1: alles in orde');
process.exit(fail ? 1 : 0);
