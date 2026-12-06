// TERRANOVA 18.1 — Munkbay Grand Central: het nieuwe centraal station van Greenisland (vervangt het oude Munkbay Central
// met 6 lijnen op straatniveau). Coördinaten in meters (blokken); o = z - CZ (zijdelings), x = langs de sporen (oost).
//   +1  Y        30 perronsporen aan 15 eilandperrons (420 m), glazen overkapping, bovenleiding, vertrekborden,
//                trappen, roltrappen en liften naar de stationshal; wisselstraten aan beide kanten (380 m)
//    0  GL       stationshal onder het spoordek: busstation (15 perrons, west), tramstation (10 sporen, oost),
//                winkelgalerij langs beide lange gevels
//   -1  GL-6     metrohal: 10 metrosporen aan 5 eilandperrons, trappen en roltrappen naar de hal
// Elke perronspoor hoort bij een lijn en een richting (ASSIGN); een trein volgt in de wisselstraat een cosinusboog van
// het doorgaande spoor van zijn lijn naar zijn perronspoor. Dezelfde functie (routeRel) wordt gebruikt voor de rijdende
// treinen (rail.js), de getekende rails (tilePaths), de bovenleiding (railinfra.js), de blokken in de tegels en de
// blokken van de dienstregeling (rijwegvergrendeling: twee rijwegen die elkaar raken, zijn nooit tegelijk bezet).
// Zonder three.js (wordt ook in de worker gebruikt).
import { B } from './blocks.js';
import { rawHeight } from './greenisland-terrain.js';
import { G } from './greenisland-data.js';

export const NAME = 'Munkbay Grand Central', STATION = 'Munkbay Central';
export const CX = 130500, CZ = 27500;
export const GL = Math.round(G + rawHeight(CX, CZ) + 0.5);   // straatniveau bij het station (oude perronhoogte)
export const LIFT = 13, Y = GL + LIFT;                       // spoordek (ballast op Y, spoorstaaf Y+1, perron Y+1)
// wisselstraat west 380 m, oost 300 m (ten oosten kruisen ICE Frankfurt en IC1 elkaar ongelijkvloers: daar moet ruimte
// blijven om 10,5 m hoogteverschil te maken)
export const PX0 = CX - 210, PX1 = CX + 210, THW = 380, THE = 300, WX0 = PX0 - THW, EX1 = PX1 + THE;
export const FLAT_W = THW + 30, FLAT_E = THE + 30; // zo ver (m) voorbij het perroneinde blijft een lijn vlak op Y

// ---------- 30 perronsporen, 15 eilandperrons ----------
const O0 = -140, PITCH = 19, PAIR = 13, EDGE = 2.2;
export const TRACKS = [];
for (let k = 1; k <= 30; k++) { const p = (k - 1) >> 1; TRACKS.push({ n: k, o: O0 + PITCH * p + (k % 2 ? 0 : PAIR), island: p + 1 }); }
export const ISLANDS = [];
for (let p = 0; p < 15; p++) ISLANDS.push({ n: p + 1, o0: TRACKS[2 * p].o + EDGE, o1: TRACKS[2 * p + 1].o - EDGE, tracks: [2 * p + 1, 2 * p + 2] });
export const O_MIN = TRACKS[0].o, O_MAX = TRACKS[29].o;

// lijnen door het station: as (o), aan welke kant ze aansluiten (W/E/beide) en de rijrichting langs s (oost = +1)
export const LINES_GC = {
  ICEF: { axis: -60, side: 'E', tx: 1, overTram: true }, AX1: { axis: -45, side: 'W', tx: -1 }, ICEA: { axis: -30, side: 'E', tx: 1 },
  IC1: { axis: -15, side: 'WE', tx: 1 }, S1: { axis: 0, side: 'WE', tx: 1 }, IC2: { axis: 15, side: 'W', tx: -1 },
};
// sporentoewijzing: dienst → spoor (kopspoor: beide richtingen) of { 1: spoor richting +s, -1: spoor richting -s }.
// Canon: 1 ICE Frankfurt, 2 AX1, 3 ICE Amsterdam, 4 IC1, 5 S1, 6 IC2. De rest is voorstel (18.1).
export const ASSIGN = {
  'ICE-F': 1, AX1: 2, 'ICE-A': 3, IC1: { 1: 4, '-1': 8 }, S1: { 1: 5, '-1': 7 }, IC2: 6,
  'ICE-FS': 9, 'EN-F': 10, 'IC-A': 11, 'EN-A': 12, AX2: 13, RE11: { 1: 14, '-1': 15 }, S1N: { 1: 16, '-1': 17 },
  RE21: 18, NT: 19, IC4: { 1: 20, '-1': 21 }, S2: { 1: 22, '-1': 23 }, 'ICE-AS': 24, AX3: 25, IC22: 26,
  IR13: { 1: 27, '-1': 28 }, RE22: 29, GW: 30,
};
// standaardspoor per lijn (diensten zonder eigen toewijzing, bv. via het OV-beheer toegevoegd)
const DEFAULT = { ICEF: 1, AX1: 2, ICEA: 3, IC1: { 1: 4, '-1': 8 }, S1: { 1: 5, '-1': 7 }, IC2: 6 };
const pick = (a, dir) => a == null ? 0 : typeof a === 'number' ? a : a[dir] || 0;
export function trackFor(sv, lineId, dir) {
  if (!LINES_GC[lineId]) return 0;
  const id = sv && (sv.base ? sv.base.id : sv.id);
  return pick(ASSIGN[id], dir) || pick(DEFAULT[lineId], dir);
}
export const isGCLine = (L) => !!(L && LINES_GC[L.id]);
const cosS = (t) => (1 - Math.cos(Math.PI * Math.max(0, Math.min(1, t)))) / 2;
// zijdelingse ligging (in z, t.o.v. de as van de lijn op deze plek) van de rijweg lijn/richting → spoor k op plek x
export function routeRel(lineId, dir, k, x) {
  const LG = LINES_GC[lineId], run = LG.tx * 2.5 * dir; // doorgaand spoor van deze richting (zoals trackOffset * dir)
  if (!k) return run;
  const tgt = TRACKS[k - 1].o - LG.axis;
  if (x >= PX0 && x <= PX1) return tgt;
  if (x < PX0 && x > WX0 && LG.side.includes('W')) return run + (tgt - run) * cosS((x - WX0) / THW);
  if (x > PX1 && x < EX1 && LG.side.includes('E')) return run + (tgt - run) * cosS((EX1 - x) / THE);
  return run;
}
export const inYard = (x) => x > WX0 && x < EX1;
// rond de wisselstraten (150 m verder): kruisingen tussen de lijnen gelijkvloers, met rijwegvergrendeling
export const nearYard = (x, z) => x > WX0 - 150 && x < EX1 + 150 && Math.abs(z - CZ) < 300;
// zijdelingse verschuiving voor rail.js (pathPoint): o zodat px = x - tz*o, pz = z + tx*o
export function shiftFor(L, p, dir, k) {
  const rel = routeRel(L.id, dir, k, p.x);
  return Math.abs(p.tx) > 0.3 ? rel / p.tx : 2.5 * dir;
}

// ---------- rijwegvergrendeling (blokken voor de dienstregeling) ----------
// perronspoor = één blok; in de wisselstraat vakken van 40 m × 4 m: twee rijwegen die elkaar (met 2 m marge aan
// elke kant van de as) raken, delen een vak en worden dus nooit tegelijk ingepland
export function blocksAt(lineId, dir, k, x, z0) {
  if (!nearYard(x, z0) || !k) return null;
  if (x >= PX0 - 10 && x <= PX1 + 10) return ['GC:T' + k];
  const o = (z0 - CZ) + routeRel(lineId, dir, k, x), xb = Math.floor(x / 40), out = [];
  for (let b = Math.floor((o - 2) / 4); b <= Math.floor((o + 2) / 4); b++) out.push(`GC:${xb}:${b}`);
  return out;
}

// ---------- rijwegen als lijnen (rails, bovenleiding, controles) ----------
// L: de RLine; geeft per rijweg (lijn, richting, spoor) de punten [x, z, y] door de wisselstraat en langs het perron
export function routesOf(lines) {
  const out = [], q = {};
  for (const L of lines) {
    const LG = LINES_GC[L.id]; if (!LG) continue;
    const used = new Map(); // spoor → richtingen
    for (const dir of [1, -1]) {
      const ks = new Set();
      for (const [id, a] of Object.entries(ASSIGN)) { const k = pick(a, dir); if (k && SERVICE_LINE[id] === L.id) ks.add(k); }
      const dk = pick(DEFAULT[L.id], dir); if (dk) ks.add(dk);
      for (const k of ks) { if (!used.has(k)) used.set(k, []); used.get(k).push(dir); }
    }
    for (const [k, dirs] of used) for (const dir of dirs) {
      const pts = [];
      for (let s = 0; s <= L.len; s += 4) {
        L.at(s, q); if (!inRegion(q.x, q.z)) continue;
        const o = shiftFor(L, q, dir, k);
        pts.push([q.x - q.tz * o, q.z + q.tx * o, q.y]);
      }
      out.push({ line: L.id, dir, k, pts });
    }
  }
  return out;
}
// welke lijn hoort bij welke dienst (gevuld door green-net / rail-green; hier vast voor de worker)
export const SERVICE_LINE = {
  'ICE-F': 'ICEF', AX1: 'AX1', 'ICE-A': 'ICEA', IC1: 'IC1', S1: 'S1', IC2: 'IC2', 'ICE-FS': 'ICEF', 'EN-F': 'ICEF', 'IC-A': 'ICEA', 'EN-A': 'ICEA',
  AX2: 'AX1', RE11: 'IC1', S1N: 'S1', RE21: 'IC2', NT: 'IC2', IC4: 'IC1', S2: 'S1', 'ICE-AS': 'ICEA', AX3: 'AX1', IC22: 'IC2', IR13: 'IC1', RE22: 'IC2', GW: 'IC2',
};

// ---------- gebied ----------
export const SB = { x0: PX0 - 8, x1: PX1 + 8, o0: O_MIN - 10, o1: O_MAX + 10 };      // stationsgebouw (perronhal)
export const REGION = { x0: WX0 - 30, x1: EX1 + 30, z0: CZ + O_MIN - 14, z1: CZ + O_MAX + 14 };
export const inRegion = (x, z) => x >= REGION.x0 && x <= REGION.x1 && z >= REGION.z0 && z <= REGION.z1;
export const inStation = (x, z) => x >= SB.x0 && x <= SB.x1 && z - CZ >= SB.o0 && z - CZ <= SB.o1;

// rijwegen in de wisselstraten als z(x) per rijweg (snel opzoeken in de tegelbouw): voor elke x de z van alle rijwegen
let YARD = null;
export function yardIndex(lines) {
  if (YARD) return YARD;
  const R = routesOf(lines), x0 = REGION.x0, n = REGION.x1 - REGION.x0 + 1, zs = [];
  for (const r of R) {
    const z = new Float32Array(n).fill(NaN);
    for (let i = 0; i < r.pts.length - 1; i++) {
      const [ax, az] = r.pts[i], [bx, bz] = r.pts[i + 1];
      const lo = Math.ceil(Math.min(ax, bx)), hi = Math.floor(Math.max(ax, bx));
      for (let x = lo; x <= hi; x++) { const t = (x - ax) / ((bx - ax) || 1); const j = x - x0; if (j >= 0 && j < n) z[j] = az + (bz - az) * t; }
    }
    zs.push(z);
  }
  YARD = { x0, n, zs, routes: R };
  return YARD;
}
// afstand tot de dichtstbijzijnde rijweg op deze plek (wisselstraat)
export function yardDist(lines, x, z) {
  const Yd = yardIndex(lines), j = Math.round(x) - Yd.x0;
  if (j < 0 || j >= Yd.n) return 1e9;
  let d = 1e9; for (const zz of Yd.zs) { const v = zz[j]; if (v === v) d = Math.min(d, Math.abs(z + 0.5 - v)); }
  return d;
}

// ---------- blokken ----------
const LIFT_X = [CX - 150, CX + 150], STAIR_X = [CX - 70, CX + 70]; // per eiland: twee liften, twee trappen met roltrap
const islandAt = (o) => ISLANDS.find(I => o >= I.o0 && o <= I.o1);
const trackNear = (o) => { for (const t of TRACKS) if (Math.abs(o - t.o) <= EDGE) return t; return null; };
// trap van de hal (GL) naar het perron (Y+1): 14 treden over 14 m, binnenste strook = roltrap
function stairStep(x, sx) { const u = x - (sx - 7); return u >= 0 && u < LIFT + 1 ? u : -1; } // trede u: vloer op GL + u + 1
export function stationColumn(x, z, col) {
  const o = z - CZ, edgeX = x <= SB.x0 + 1 || x >= SB.x1 - 1, edgeO = o <= SB.o0 + 1 || o >= SB.o1 - 1;
  // reizigersvloer (straatniveau) en fundering
  for (let y = Math.max(1, GL - 4); y < GL; y++) col[y] = B.CONCRETE;
  col[GL] = (Math.floor(x / 3) + Math.floor(z / 3)) % 2 ? B.MARBLE : B.GRANITE;
  for (let y = GL + 1; y <= Y + 18; y++) col[y] = 0;
  let t = GL;
  const I = islandAt(o), tk = trackNear(o);
  const inPlat = x >= PX0 && x <= PX1;
  // pijlers onder het dek: in de tussenstrook tussen twee eilandparen, om de 24 m
  const gap = !I && !tk && o > O_MIN && o < O_MAX;
  const pier = gap && Math.abs(((x - CX) % 24 + 24) % 24 - 12) < 1 && !lowerRoad(x - CX, o);
  if (pier) for (let y = GL + 1; y < Y - 2; y++) col[y] = B.CONCRETE;
  // dek
  let open = false; // trapgat
  if (I && inPlat) for (const sx of STAIR_X) { const u = stairStep(x, sx); const mid = (I.o0 + I.o1) / 2; if (u >= 0 && Math.abs(o - mid) <= 2) {
    open = true;
    const fy = GL + 1 + Math.min(u, LIFT); for (let y = GL + 1; y < fy; y++) col[y] = B.CONCRETE;
    col[fy] = o - mid > 0.5 ? B.ESCALATOR : B.TILE; t = Math.max(t, fy);
  } }
  if (!open) { col[Y - 2] = B.CONCRETE; col[Y - 1] = B.CONCRETE; col[Y] = B.CONCRETE; t = Math.max(t, Y); }
  if (tk) { col[Y] = Math.abs(o - tk.o) < EDGE - 0.6 ? B.BALLAST : B.GRAVEL; }
  else if (I && inPlat && !open) {
    const d = Math.min(o - I.o0, I.o1 - o);
    col[Y + 1] = d < 0.6 ? B.LINE_WHITE : d < 1.2 ? B.LINE_YELLOW : B.TILE; t = Math.max(t, Y + 1);
    const mid = (I.o0 + I.o1) / 2, xs = Math.round(x - CX);
    // borstwering rond de trapgaten
    for (const sx of STAIR_X) { const u = x - (sx - 7); if (u >= -1 && u <= LIFT + 1 && Math.abs(o - mid) > 2 && Math.abs(o - mid) <= 2.9) { col[Y + 2] = B.GLASS; t = Math.max(t, Y + 2); } }
    // liften: schacht van glas, liftvloer in de hal en op het perron
    for (const lx of LIFT_X) if (Math.abs(x - lx) <= 1.5 && Math.abs(o - mid) <= 1.5) {
      const wall = Math.abs(x - lx) > 0.5 || Math.abs(o - mid) > 0.5;
      if (wall) { const door = o - mid < -0.5 && Math.abs(x - lx) <= 0.5; for (let y = GL + 1; y <= Y + 4; y++) col[y] = door && (y <= GL + 2 || (y >= Y + 2 && y <= Y + 3)) ? 0 : y === Y + 1 ? B.TILE : B.GLASS; for (let y = Y - 2; y <= Y; y++) col[y] = door ? B.CONCRETE : B.GLASS; }
      else { for (let y = GL; y <= Y + 4; y++) col[y] = 0; col[GL] = B.ELEVATOR; col[Y + 1] = B.ELEVATOR; col[Y + 5] = B.METAL; }
      t = Math.max(t, Y + 5);
    }
    // vertrekborden (midden van het perron, om de 70 m) en infozuilen, banken aan beide kanten van het midden
    if (Math.abs(o - mid) < 0.6 && ((xs + 35) % 70 + 70) % 70 === 0) { col[Y + 2] = B.POST; col[Y + 3] = B.POST; col[Y + 4] = B.DEPARTURE_BOARD; t = Math.max(t, Y + 4); }
    else if (Math.abs(o - mid) < 0.6 && ((xs + 17) % 70 + 70) % 70 === 0) { col[Y + 2] = B.SIGN; col[Y + 3] = B.SIGN; t = Math.max(t, Y + 3); }
    else if (Math.abs(Math.abs(o - mid) - 1.6) < 0.5 && ((xs % 23) + 23) % 23 === 11 && !STAIR_X.some(sx => Math.abs(x - sx) < 10) && !LIFT_X.some(lx => Math.abs(x - lx) < 4)) { col[Y + 2] = B.BENCH; t = Math.max(t, Y + 2); }
    else if (Math.abs(o - mid) < 0.6 && ((xs % 47) + 47) % 47 === 5 && !STAIR_X.some(sx => Math.abs(x - sx) < 10)) { col[Y + 2] = B.TICKET; t = Math.max(t, Y + 2); }
  } else if (!tk && !I) {
    // tussenstrook (bovenleidingsmasten en dakkolommen) of rand
    if (Math.abs(((x - CX) % 36 + 36) % 36 - 18) < 0.6 && o > O_MIN && o < O_MAX) { for (let y = Y + 1; y <= Y + 15; y++) col[y] = B.METAL; t = Math.max(t, Y + 15); }
  }
  // perroneinde voor kopsporen en stootjuk
  if (tk && (x < PX0 || x > PX1)) {
    const ends = TRACK_ENDS[tk.n - 1];
    if ((x < PX0 && !ends.W) || (x > PX1 && !ends.E)) { col[Y] = B.CONCRETE; if (Math.abs(x - (x < PX0 ? PX0 - 2 : PX1 + 2)) < 0.6) { col[Y + 1] = B.PAINT_RED; col[Y + 2] = B.PAINT_RED; t = Math.max(t, Y + 2); } }
  }
  // overkapping: glas met stalen spanten, iets gebogen (hoger in het midden)
  if (inPlat || (x > PX0 - 6 && x < PX1 + 6)) {
    const rf = Y + 15 + Math.round(3 * Math.cos(Math.PI * (o - (O_MIN + O_MAX) / 2) / (O_MAX - O_MIN + 30)));
    col[rf] = ((Math.round(x) % 18) === 0 || Math.round(o) % 19 === 0) ? B.METAL : B.GLASS; t = Math.max(t, rf);
  }
  // gevel van de perronhal: glas op de korte kanten boven het dek (met openingen voor de sporen), beton beneden
  if (edgeO) { const gate = lowerRoad(x - CX, o); for (let y = GL + 1; y <= Y + 14; y++) col[y] = gate && y < Y - 3 ? 0 : y < Y - 2 ? ((Math.round(x) % 12 < 2) ? B.CONCRETE : (y < GL + 4 && Math.round(x) % 24 > 8 && Math.round(x) % 24 < 16 ? 0 : B.GLASS)) : B.GLASS; t = Math.max(t, Y + 14); }
  if (edgeX && !tk) { for (let y = GL + 1; y <= Y + 14; y++) if (y >= Y + 1 || Math.round(o) % 19 < 3) col[y] = y < Y - 2 ? B.CONCRETE : B.GLASS; t = Math.max(t, Y + 14); }
  t = Math.max(t, lowerColumn(x, o, col, open));
  if (edgeO && lowerRoad(x - CX, o)) col[GL] = TRAM_TRACKS.some(q => Math.abs(x - CX - q.xr) < 1.6) ? B.COBBLE : B.ASPHALT;
  // verlichting van de hal (straatniveau): lampen onder het dek
  if (!open && !pier && col[Y - 3] === 0 && Math.round(x) % 8 === 0 && Math.round(o) % 8 === 0) col[Y - 3] = B.LAMP;
  return t;
}
// welke uiteinden heeft elk spoor (W, E): afgeleid van de toewijzing
export const TRACK_ENDS = TRACKS.map(() => ({ W: false, E: false }));
for (const [id, a] of Object.entries(ASSIGN)) for (const dir of [1, -1]) { const k = pick(a, dir); if (!k) continue; const LG = LINES_GC[SERVICE_LINE[id]]; if (LG.side.includes('W')) TRACK_ENDS[k - 1].W = true; if (LG.side.includes('E')) TRACK_ENDS[k - 1].E = true; }
// wisselstraat (buiten de perronhal): spoordek op Y langs elke rijweg; daaronder pijlers of een talud
export function yardColumn(x, z, col, gy, t, lines) {
  const d = yardDist(lines, x, z);
  if (d > 4.2) return -1;
  const low = Y - gy <= 6, pier = !low && Math.abs(((x - CX) % 24 + 24) % 24 - 12) < 1 && d < 1.6;
  // onder het dek: talud (laag) of vrije ruimte met pijlers (de straat blijft); erboven niets van de oude stad
  for (let y = gy + 1; y < Y - 2; y++) col[y] = low ? B.GRAVEL : pier ? B.CONCRETE : (y <= gy && col[y]) ? col[y] : 0;
  for (let y = Y + 1; y <= Math.max(t, Y + 8); y++) col[y] = 0;
  col[Y - 2] = B.CONCRETE; col[Y - 1] = B.CONCRETE;
  if (d > 3.4) { col[Y] = B.CONCRETE; col[Y + 1] = B.METAL; return Math.max(gy, Y + 1); } // borstwering
  col[Y] = d < 1.9 ? B.BALLAST : B.GRAVEL;
  return Math.max(gy, Y);
}

// ---------- reizigers op de perrons (js/passengers.js): strook langs elk perronspoor, op het eiland ernaast ----------
// passengers rekent zijdelings vanaf de lijnas: z = as + tx * side * lat; hier side = teken van tx en lat = z - as
const laneOf = (lineId, k) => {
  const LG = LINES_GC[lineId], t = TRACKS[k - 1], odd = k % 2 === 1;
  const near = odd ? t.o + 2.7 : t.o - 2.7, far = odd ? t.o + 4.6 : t.o - 4.6, sg = Math.sign(LG.tx);
  const a = (near - LG.axis) * sg, b = (far - LG.axis) * sg;
  return { id: 'gc' + k, side: sg, a, b };
};
export function paxLanes(L) {
  const ks = new Set();
  for (const [id, a] of Object.entries(ASSIGN)) if (SERVICE_LINE[id] === L.id) for (const dir of [1, -1]) { const k = pick(a, dir); if (k) ks.add(k); }
  return [...ks].map(k => laneOf(L.id, k));
}
export function paxDoor(L, dir, sv) { const k = trackFor(sv, L.id, dir); return k ? laneOf(L.id, k) : null; }

// ---------- 18.1 fase 2b: straatniveau (bus, tram, winkels) en metrohal ----------
// x-banden (xr = x - CX): bus -208..-160, hal -150..150 (trappen/liften van de perrons), tram 160..208
export const BUS = { xr0: -208, xr1: -160, lane: [-207, -193], bays: 15 };
export const TRAM = { xr0: 161, xr1: 208, tracks: 10 };
export const TRAM_FAN_O = O_MAX - 75; // 18.2: noordelijk deel van het tramstation: wisselwaaier naar de straat (geen perrons)
export const METRO = { y: GL - 11, tracks: 10, xr0: -140, xr1: 140, mids: [-100, -50, 0, 50, 100] }; // perronvloer op y, sporen een blok lager
// 18.2: metrolijnen die door de hal rijden (o van het spoormidden van hun perron); hun sporen lopen door de kopwanden
export const METRO_THRU = new Set();
export const METRO_RAIL_Y = METRO.y - 1;
export const inMetroHall = (x, z) => Math.abs(x - CX) <= METRO.xr1 + 4 && Math.abs(z - CZ) < 128;
export const SHOPS = { xr0: -140, xr1: 140, unit: 12 };
const BAY_O0 = O_MIN - 4, BAY_W = (O_MAX - O_MIN + 8) / BUS.bays;
export const BAYS = Array.from({ length: BUS.bays }, (_, i) => ({ n: i + 1, o0: BAY_O0 + i * BAY_W, o1: BAY_O0 + (i + 1) * BAY_W }));
export const TRAM_TRACKS = Array.from({ length: TRAM.tracks }, (_, i) => ({ n: i + 1, xr: TRAM.xr0 + Math.floor(i / 2) * 9.4 + (i % 2 ? 7.8 : 1.6) }));
export const METRO_TRACKS = METRO.mids.flatMap((m, j) => [{ n: 2 * j + 1, o: m - 4 }, { n: 2 * j + 2, o: m + 4 }]);
const lowerRoad = (xr, o) => (xr >= BUS.lane[0] && xr <= BUS.lane[1]) || TRAM_TRACKS.some(t => Math.abs(xr - t.xr) < 1.6);
export function lowerColumn(x, o, col, open) {
  const xr = x - CX; let t = GL;
  const set = (y, b) => { col[y] = b; if (y > t) t = y; };
  const inner = o > SB.o0 + 1 && o < SB.o1 - 1;
  // busstation: rijbaan langs de westgevel, perrons met abri, bord en bank (zaagtand: elke halte zijn eigen vak)
  if (xr >= BUS.xr0 && xr <= BUS.xr1 && inner) {
    if (xr >= BUS.lane[0] && xr <= BUS.lane[1]) { col[GL] = Math.abs(xr - (BUS.lane[0] + BUS.lane[1]) / 2) < 0.5 && Math.round(o) % 6 < 3 ? B.LINE_WHITE : B.ASPHALT; for (let y = GL + 1; y < Y - 2; y++) col[y] = 0; return t; }
    const bay = BAYS.find(b => o >= b.o0 && o < b.o1);
    if (bay && xr > BUS.lane[1] && xr <= BUS.lane[1] + 6) {
      const d = o - bay.o0;
      set(GL + 1, xr < BUS.lane[1] + 1 ? B.LINE_YELLOW : B.TILE);
      if (d < 0.8) for (let y = GL + 2; y <= GL + 4; y++) set(y, B.GLASS); // scheiding tussen de perrons
      if (xr > BUS.lane[1] + 4) set(GL + 5, B.GLASS); else if (xr > BUS.lane[1] + 1) set(GL + 5, B.GLASS);
      if (Math.abs(d - BAY_W / 2) < 0.6 && Math.abs(xr - (BUS.lane[1] + 3)) < 0.6) { set(GL + 2, B.POST); set(GL + 3, B.DEPARTURE_BOARD); }
      else if (Math.abs(d - BAY_W / 2 - 3) < 0.6 && Math.abs(xr - (BUS.lane[1] + 5)) < 0.6) set(GL + 2, B.BENCH);
      else if (Math.abs(d - 2) < 0.6 && Math.abs(xr - (BUS.lane[1] + 4)) < 0.6) { set(GL + 2, B.SIGN); set(GL + 3, B.SIGN); }
      return t;
    }
    return t;
  }
  // tramstation: 10 kopsporen (noord-zuid, in de vloer) aan 5 eilandperrons
  if (xr >= TRAM.xr0 && xr <= TRAM.xr1 && inner) {
    const tk = TRAM_TRACKS.find(q => Math.abs(xr - q.xr) < 1.6);
    if (tk) { const d = Math.abs(xr - tk.xr); col[GL] = Math.abs(d - 0.72) < 0.3 ? B.METAL : B.COBBLE; for (let y = GL + 1; y < Y - 2; y++) col[y] = 0;
      if (o < O_MIN + 2) { set(GL + 1, B.PAINT_RED); } // stootjuk aan het zuideinde
      return t; }
    const pair = Math.floor((xr - TRAM.xr0) / 9.4), px = xr - TRAM.xr0 - pair * 9.4;
    if (pair >= 0 && pair < 5 && px > 3.2 && px < 6.2 && o > O_MIN + 2 && o < TRAM_FAN_O - 2) {
      const e = Math.min(px - 3.2, 6.2 - px);
      set(GL + 1, e < 0.6 ? B.LINE_YELLOW : B.TILE);
      const oi = Math.round(o);
      if (Math.abs(px - 4.7) < 0.6 && ((oi % 40) + 40) % 40 === 0) { set(GL + 2, B.POST); set(GL + 3, B.DEPARTURE_BOARD); }
      else if (Math.abs(px - 4.7) < 0.6 && ((oi % 40) + 40) % 40 === 20) set(GL + 2, B.BENCH);
      else if (Math.abs(px - 4.7) < 0.6 && ((oi % 40) + 40) % 40 === 10) set(GL + 2, B.TICKET);
      if (e > 0.6 && ((oi % 40) + 40) % 40 < 12) set(GL + 5, B.GLASS); // abri
    }
    return t;
  }
  // winkelgalerij: winkels van 12 m langs beide lange gevels (diepte 6 m), glazen pui met deur, uithangbord, inrichting
  if (xr >= SHOPS.xr0 && xr <= SHOPS.xr1 && !open) {
    const dIn = o < 0 ? o - SB.o0 : SB.o1 - o; // afstand tot de gevel
    if (dIn > 1 && dIn <= 8) {
      const u = Math.floor((xr - SHOPS.xr0) / SHOPS.unit), ux = xr - SHOPS.xr0 - u * SHOPS.unit, kinds = [B.FOOD_SHELF, B.TECH_SHELF, B.TOY_SHELF, B.PERFUME_SHELF, B.SHOE_SHELF, B.BOOKSHELF, B.SHELF];
      const kind = kinds[(u + (o < 0 ? 3 : 0)) % kinds.length];
      if (ux < 0.6) { for (let y = GL + 1; y <= GL + 5; y++) set(y, B.PANEL_WHITE); return t; } // tussenmuur
      if (dIn > 7.4) { // pui
        const door = Math.abs(ux - 6) < 1.5;
        for (let y = GL + 1; y <= GL + 5; y++) if (!(door && y <= GL + 3)) set(y, y === GL + 5 ? (u % 3 === 0 ? B.AWNING_RED : u % 3 === 1 ? B.AWNING_BLUE : B.SIGN) : B.GLASS);
        return t;
      }
      col[GL] = B.PLANKS; set(GL + 6, B.PANEL_WHITE); // eigen plafond
      if (dIn < 2.2 && ux > 1 && ux < 11) { set(GL + 1, kind); set(GL + 2, kind); }
      else if (Math.abs(dIn - 5) < 0.6 && Math.abs(ux - 3) < 0.6) { set(GL + 1, B.COUNTER); set(GL + 2, B.CASH_REGISTER); }
      else if (Math.abs(dIn - 4.5) < 0.6 && ux > 6 && ux < 10) set(GL + 1, kind);
      else if (Math.abs(dIn - 3.5) < 0.6 && Math.abs(ux - 3) < 0.6) set(GL + 5, B.LAMP);
      return t;
    }
  }
  // metrohal (-1): onder het middendeel; 5 eilandperrons met elk twee sporen (oost-west), trap met roltrap naar de hal
  if (xr >= METRO.xr0 - 4 && xr <= METRO.xr1 + 4 && o > -128 && o < 128) {
    const my = METRO.y, wall = xr < METRO.xr0 - 2 || xr > METRO.xr1 + 2 || o < -126 || o > 126;
    for (let y = my - 3; y < GL; y++) col[y] = B.CONCRETE;
    const thru = METRO.mids.find(m => METRO_THRU.has(m) && Math.abs(o - m) < 7.6);
    if (wall && thru !== undefined && (xr < METRO.xr0 - 2 || xr > METRO.xr1 + 2)) { for (let y = my; y <= my + 7; y++) col[y] = 0; col[my - 1] = Math.abs(Math.abs(o - thru) - 4) < 1.8 ? (Math.abs(Math.abs(Math.abs(o - thru) - 4) - 0.72) < 0.3 ? B.METAL : B.BALLAST) : B.CONCRETE; return t; } // tunnelmond
    if (wall) return t;
    for (let y = my + 1; y < GL - 1; y++) col[y] = 0; col[GL - 1] = B.CONCRETE;
    const mt = METRO_TRACKS.find(q => Math.abs(o - q.o) < 1.8), mid = METRO.mids.find(m => Math.abs(o - m) < 2.2);
    if (mt) { col[my] = 0; col[my - 1] = Math.abs(Math.abs(o - mt.o) - 0.72) < 0.3 ? B.METAL : B.BALLAST; if ((xr < METRO.xr0 + 1 || xr > METRO.xr1 - 1) && !METRO.mids.some(m => METRO_THRU.has(m) && Math.abs(mt.o - m) < 5)) col[my] = B.PAINT_RED; }
    else if (mid !== undefined) {
      const e = 2.2 - Math.abs(o - mid); col[my] = e < 0.6 ? B.LINE_YELLOW : B.TILE;
      // trap met roltrap (6 treden) van de hal naar het perron, aan het oosteinde van het midden
      const u = Math.floor(xr); if (u >= 0 && u < GL - 1 - my && o - mid >= -1 && o - mid <= 0) { const fy = GL - 1 - u; for (let y = fy + 1; y <= GL; y++) col[y] = 0; for (let y = my; y < fy; y++) col[y] = B.CONCRETE; col[fy] = o === mid ? B.ESCALATOR : B.TILE; } // trap 2 m breed: vrij van het profiel van de metro (sporen op 4 m)
      else if (Math.abs(o - mid) < 0.6 && ((Math.round(xr) % 30) + 30) % 30 === 15) { col[my + 1] = B.POST; col[my + 2] = B.DEPARTURE_BOARD; }
      else if (Math.abs(o - mid) < 0.6 && ((Math.round(xr) % 30) + 30) % 30 === 7) col[my + 1] = B.BENCH;
    } else col[my] = B.TILE;
    if (Math.round(xr) % 10 === 0 && Math.round(o) % 10 === 0 && !col[GL - 2]) col[GL - 2] = B.LAMP;
    // trapgat in de hal: borstwering
    if (mid !== undefined && xr >= -1 && xr < GL - my && Math.abs(o - mid) > 1 && Math.abs(o - mid) <= 2.3) set(GL + 1, B.GLASS);
  }
  return t;
}
