// Greenisland – het centrale netwerkmodel voor het spoor: lijnen (uit greenisland-routes.js), stations, hellingsprofielen,
// tunnels (ook onder de Noordzee), viaducten en ongelijkvloerse kruisingen. Dezelfde gegevens worden gebruikt voor de
// blokken in de tegels, de rijdende treinen, de dienstregeling, de vertrekborden en de kaart.
import { RLine, TRACK, BED } from './rline.js';
import { rawHeight, coastDist } from './greenisland-terrain.js';
import { LINE_PLAN, METRO_LINES, G, CENTRAL } from './greenisland-data.js';
import { RAIL } from './greenisland-routes.js';
import { TRAMS } from './greenisland-trams.js';
import { GC_TRAM_TRACK } from './greenisland-trams-gc.js'; // 18.2: voegt T16–T20 (vanaf Grand Central) aan TRAMS toe
import * as GCm from './greenisland-gc.js';
import { Y as GC_Y, FLAT_W, FLAT_E, LINES_GC, nearYard as gcRegion } from './greenisland-gc.js';

// grond voor het hellingsprofiel: onder zee diep (het spoor duikt in een tunnel), op land de echte grond
// (internationale lijnen en de AX1 rijden onder de stad door: 'deep' meter onder de grond)
const groundFor = (L) => (x, z) => { const m = coastDist(x, z), h = rawHeight(x, z); if (L.international) return G + (m < 900 ? Math.min(h, 0) - 30 : h - 30); if (L.metro) return G + Math.max(h - L.deep, -7); if (L.deep) return G + Math.max(h, 0) - L.deep; return G + (m < 60 ? Math.max(h, 2) : h); };
// wat er boven het spoor ligt: onder zee telt het water mee
const coverFor = (L) => L.international ? (x, z) => { const m = coastDist(x, z), h = rawHeight(x, z); return G + (m < 900 ? Math.max(h, 0) + 30 : h); } : L.deep ? (x, z) => G + Math.max(0, rawHeight(x, z)) : null;

// metro: het tracé volgt rechtstreeks de geplande punten; bij elk station een recht stuk, daartussen ronde bogen
function metroWay(plan) {
  const v = plan.via, pts = [];
  for (let i = 0; i < v.length; i++) {
    const p = v[i];
    if (p.wp) { pts.push([p.x, p.z]); continue; }
    const a = v[Math.max(0, i - 1)], b = v[Math.min(v.length - 1, i + 1)];
    let dx = b.x - a.x, dz = b.z - a.z; const l = Math.hypot(dx, dz) || 1; dx /= l; dz /= l;
    if (p.gc !== undefined) { dx = Math.sign(dx) || 1; dz = 0; } // 18.2: door de metrohal van Grand Central (oost-west)
    const h = p.gc !== undefined ? 380 : p.len / 2 + 40;
    const k0 = i === 0 && p.gc !== undefined ? 220 : h, k1 = i === v.length - 1 && p.gc !== undefined ? 220 : h; // 18.2: kopspoor in Grand Central net voorbij de hal
    if (i === 0 && p.gc === undefined) pts.push([p.x - dx * (h + 90), p.z - dz * (h + 90)]); // kopspoor achter het eindstation
    pts.push([p.x - dx * k0, p.z - dz * k0], [p.x, p.z], [p.x + dx * k1, p.z + dz * k1]);
    if (i === v.length - 1 && p.gc === undefined) pts.push([p.x + dx * (h + 90), p.z + dz * (h + 90)]);
  }
  let q = pts;
  for (let it = 0; it < 3; it++) { const r = [q[0]]; for (let i = 0; i < q.length - 1; i++) { const a = q[i], b = q[i + 1]; r.push([a[0] * 0.75 + b[0] * 0.25, a[1] * 0.75 + b[1] * 0.25], [a[0] * 0.25 + b[0] * 0.75, a[1] * 0.25 + b[1] * 0.75]); } r.push(q[q.length - 1]); q = r; }
  return q;
}
function build() {
  const lines = [], trams = [], levels0 = new Map();
  for (const [id, plan] of [...Object.entries(LINE_PLAN), ...Object.entries(METRO_LINES)]) {
    const L = new RLine(id, plan, plan.metro ? metroWay(plan) : RAIL[id], groundFor(plan), coverFor(plan));
    L.metro = !!plan.metro;
    L.international = plan.international || null;
    L.findStations();
    // 18.2: lijnen door de metrohal van Grand Central: perron op de hal, sporen op 4 m van het midden (eilandperron)
    const gv = plan.metro && plan.via.find(v => v.gc !== undefined);
    if (gv) { GCm.METRO_THRU.add(gv.gc); const st = L.stations.find(t => t.name === gv.name), c = st.s;
      levels0.set(gv.name + ':' + id, GCm.METRO_RAIL_Y); st.flat0 = st.flat1 = 120;
      for (let s = Math.max(0, c - 420); s <= Math.min(L.len, c + 420); s += 8) { const p = L.at(s); if (GCm.inRegion(p.x, p.z) || GCm.inStation(p.x, p.z)) L.anchors.push({ s, y: GCm.METRO_RAIL_Y }); }
      L.trackAt = (s) => { const d = Math.abs(s - c), k = Math.max(0, Math.min(1, (d - 200) / 60)); return 4 + (TRACK - 4) * k * k * (3 - 2 * k); }; }
    for (const st of L.stations) if (st.central) { const e = LINES_GC[id] && LINES_GC[id].tx < 0; st.flat0 = e ? FLAT_E : FLAT_W; st.flat1 = (e ? FLAT_W : FLAT_E) + (LINES_GC[id] && LINES_GC[id].flatE || 0); } // 18.1: Grand Central op +1, vlak tot voorbij de wisselstraten
    lines.push(L);
  }
  // trams: rijden op straatniveau over de lanen (hoogte rechtstreeks van de straat, geen tunnels of viaducten)
  for (const [id, t] of Object.entries(TRAMS)) {
    const plan = { name: t.name, color: t.color, vmax: 14, rmin: 25, tram: true, canon: false, canonNote: 'lijnnummer canon, ligging voorstel', via: t.stops.map(st => ({ name: st.name, x: st.x, z: st.z, len: 50 })) };
    const L = new RLine(id, plan, t.pts, () => 0, null);
    L.tram = true; L.metro = false; L.international = null;
    L.findStations();
    for (let i = 0; i < L.n; i++) { const f = L.s[i] / 8, k = Math.min(t.ys.length - 2, Math.floor(f)); L.y[i] = Math.round(t.ys[k] + (t.ys[k + 1] - t.ys[k]) * (f - k)); }
    if (t.yAt) for (let i = 0; i < L.n; i++) L.y[i] = t.yAt(L.x[i], L.z[i]);
    if (t.gc) { // 18.2: in de hal sporen op 3,1 m (eilandperron), na de noordgevel op 2,5 m (tramzone in de straat)
      let sg = 0; for (let i = 0; i < L.n; i++) if (L.z[i] > GCm.CZ + GCm.SB.o1 + 6) { sg = L.s[i]; break; }
      L.gcTram = t.gc; L.trackAt = (s) => { const k = Math.max(0, Math.min(1, (s - sg) / 20)); return GC_TRAM_TRACK + (TRACK - GC_TRAM_TRACK) * k; }; }
    for (const st of L.stations) st.y = Math.round(L.at(st.s).y);
    L.kind.fill(0); L.tunnels = []; L.viaducts = [];
    trams.push(L);
  }
  // Munkbay Central ligt op straatniveau (ook voor de lijnen die daarna onder de stad duiken)
  levels0.set('Munkbay-Centraal:M1', GCm.METRO_RAIL_Y - 12); // 18.2: M1 kruist onder de metrohal-lijnen door
  const levels = new Map([['Munkbay Central', GC_Y], ...levels0]); // 18.1: Munkbay Grand Central ligt op +1 (13 m boven de straat)
  void CENTRAL;
  for (const L of lines) L.profile(levels);
  for (const L of lines) L.buildGrid();
  const crossings = [];
  for (let a = 0; a < lines.length; a++) for (let b = a + 1; b < lines.length; b++) {
    const A = lines[a], Bl = lines[b];
    // snelle voortest: liggen de lijnen ergens dicht bij elkaar?
    for (let i = 0; i < Bl.n - 1; i += 2) {
      if (i % 16 === 0 && !A.near(Bl.x[i], Bl.z[i], 70)) { i += 12; continue; } // 64 m verder: een kruising valt nooit tussen twee meetpunten
      const q = A.near(Bl.x[i], Bl.z[i], 6);
      if (!q) continue;
      if (A.stationAt(q.s) || Bl.stationAt(Bl.s[i])) continue;
      if (gcRegion(Bl.x[i], Bl.z[i]) && !A.metro && !Bl.metro) continue; // 18.1: in de wisselstraat van Grand Central gelijkvloers (rijwegvergrendeling)
      const dA = A.at(q.s), dB = Bl.at(Bl.s[i]);
      void dA; void dB; // ook bijna evenwijdige lijnen die over elkaar zouden lopen, worden gescheiden
      if (crossings.some(c => c.b === Bl && Math.abs(c.sb - Bl.s[i]) < 200)) continue;
      const under = Bl.kind[i] === 1;
      crossings.push({ a: A, b: Bl, sa: q.s, sb: Bl.s[i], x: Bl.x[i], z: Bl.z[i], under });
    }
  }
  const pre = new Set();
  for (const T of trams) if (!T.grid) T.buildGrid();
  for (const L of lines) if (LINES_GC[L.id] && LINES_GC[L.id].overTram) {
    for (let s = 0; s < L.len; s += 8) { const p = L.at(s); let best = null;
      for (const T of trams) { const q = T.near(Math.floor(p.x), Math.floor(p.z), 14); if (q && (!best || q.y > best.y)) best = q; }
      if (best && !L.stationAt(s) && !gcRegion(p.x, p.z)) { L.anchors.push({ s, y: best.y + 11 }); pre.add(L); } }
    // tussen twee kruisingen met de tramstraat niet tussendoor naar beneden (geen spoor op straathoogte door de stad)
    const mine = L.anchors.filter(a => a.y > 0 && pre.has(L)).sort((a, b) => a.s - b.s);
    for (let k = 1; k < mine.length; k++) if (mine[k].s - mine[k - 1].s > 8 && mine[k].s - mine[k - 1].s < 1600) for (let s = mine[k - 1].s + 8; s < mine[k].s; s += 8) L.anchors.push({ s, y: Math.max(mine[k - 1].y, mine[k].y) });
  }
  // 18.2: andere metrolijnen kruisen onder de metrohal-lijnen door (minstens 11 m lager, niet in de wisselstraat-uitzondering)
  { const hall = lines.filter(L => L.metro && L.trackAt);
    for (const L of lines) if (L.metro && !L.trackAt) for (let s = 0; s < L.len; s += 8) { const p = L.at(s); if (L.stationAt(s)) continue;
      for (const H of hall) { const q = H.near(Math.floor(p.x), Math.floor(p.z), 18); if (q && p.y > q.y - 11) { L.anchors.push({ s, y: q.y - 11 }); pre.add(L); break; } } } }
  // 18.2: metrolijnen van de metrohal liggen ondiep (11 m onder de straat): waar ze schuin naast een spoorlijn lopen
  // (geen echte kruising, < 16 m opzij), duiken ze minstens 10,5 m onder dat spoor
  for (const L of lines) if (L.metro && L.trackAt) {
    for (let s = 0; s < L.len; s += 8) { const p = L.at(s); if (L.stationAt(s) || GCm.inRegion(p.x, p.z) || GCm.inStation(p.x, p.z)) continue;
      for (const A of lines) if (!A.metro && !A.tram && A !== L) { const q = A.near(Math.floor(p.x), Math.floor(p.z), 16); if (q && Math.abs(q.y - p.y) < 10.5 && q.y > p.y - 2) { L.anchors.push({ s, y: q.y - 10.5 }); pre.add(L); } } }
  }
  for (const L of pre) { L.profile(levels); L.buildGrid(); }
  // alleen bijsturen als de twee sporen niet al ver genoeg boven elkaar liggen
  // (treinen zijn 6 m hoog, met brugdek en marge: minstens 10,5 m tussen de twee sporen)
  const need = crossings.filter(c => Math.abs(c.a.at(c.sa).y - c.b.at(c.sb).y) < 10.5);
  for (const c of need) { const ya = c.a.at(c.sa).y; if (c.b.metro) { const yb = c.b.at(c.sb).y, cov = c.b.cover[c.b.idx(c.sb)], okU = ya - 10.5 >= 5, okO = cov - (ya + 10.5) >= 9; c.under = okU && okO ? yb < ya : !okO; } c.y = c.under ? ya - 10.5 : ya + 10.5; /* de metro gaat over een diepere lijn heen, nooit onder zeeniveau */ c.b.anchors.push({ s: c.sb, y: c.y }); }
  // Blokstad 13: ook naast het kruispunt, zolang de twee tunnels elkaar zijdelings raken (scherpe hoek, < 16 m), de
  // scheiding van 10,5 m vasthouden (anders ligt een lijn 36 m verder nog maar 8,5 m boven de andere: laag plafond)
  for (const c of need) {
    const off = c.y - c.a.at(c.sa).y;
    for (let ds = -160; ds <= 160; ds += 8) {
      if (!ds) continue;
      const sb = c.sb + ds; if (sb < 0 || sb > c.b.len) continue;
      const p = c.b.at(sb), r = c.a.near(Math.floor(p.x), Math.floor(p.z), 16);
      if (!r || c.b.stationAt(sb)) continue;
      c.b.anchors.push({ s: sb, y: r.y + off });
    }
  }
  const touched = new Set([...need.map(c => c.b), ...pre]);
  // 18.1: door het hogere Grand Central komt de ICE Frankfurt ten oosten van het station boven de grond waar hij op main
  // al in een tunnel lag; waar hij de straat van tram T1 raakt, blijft hij als viaduct minstens 11 m boven de tram
  for (const L of touched) { L.profile(levels); L.buildGrid(); }
  for (const L of trams) L.buildGrid();
  return { lines: [...lines, ...trams], crossings, levels };
}
export const NET = build();
export const LINES = NET.lines;
export const LINE = Object.fromEntries(LINES.map(L => [L.id, L]));
export function stationsOf(lines) {
  const m = new Map();
  for (const L of lines) for (const st of L.stations) {
    const p = L.at(st.s);
    let e = m.get(st.name);
    if (!e) m.set(st.name, e = { name: st.name, x: p.x, z: p.z, y: st.y ?? p.y, lines: [], stops: [], intl: !!st.intl });
    e.lines.push(L.id); e.stops.push({ line: L.id, s: st.s });
  }
  return [...m.values()];
}
export const STATIONS_ALL = stationsOf(LINES);
export function trackOffset(L, s) {
  if (L.trackAt) return L.trackAt(s); // bussen: midden van de rijstrook
  if (L.single) { let k = 0; for (const st of L.stations) { const a = Math.max(0, Math.min(1, (s - (st.s0 - 90)) / 60)), b = 1 - Math.max(0, Math.min(1, (s - (st.s1 + 30)) / 60)); k = Math.max(k, Math.min(a, b)); } return TRACK * k * k * (3 - 2 * k); }
  return TRACK;
}
export { TRACK, BED };
