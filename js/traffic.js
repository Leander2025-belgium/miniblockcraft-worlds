// Verkeer: auto's, bussen, trams, treinen en voetgangers op een echt netwerk van wegen en sporen.
// De paden van alle geladen tegels worden aan elkaar gekoppeld: voertuigen rijden over tegelgrenzen,
// slaan af op kruispunten, houden afstand, bussen stoppen aan haltes, trams en treinen aan perrons.
// Trams en treinen bestaan alleen waar er echt sporen liggen.
import { TRAIN_LINES, trainLine, plannedTrack, trackDir, lineOfTrack, pickTrainLine } from './raillines.js';
import * as THREE from 'three';
import { Trips } from './ovtrips.js';
import { METRO_LEAVES, buildModels, CAR_COLORS, BUS_COLORS, TRAM_COLORS, METRO_COLORS, SHIRTS, PANTS, SKIN, HAIR } from './vehicles.js';

const NET_OF = { car: 'road', carM: 'road', walk: 'walk', tram: 'tram', train: 'rail', boat: 'water', boatL: 'water', sea: 'sea', metro: 'metro' };
import { SHIP_TYPES, shipTypeFor } from './vessel.js';
import { periodOfHour, scaled, DWELL, HEADWAY } from './service.js';
const RANGE = 430;
const BOX_DIM = { car: [1.8, 1.45], bus: [2.55, 3.1], tram: [2.4, 3.3], train: [2.9, 4.0], metro: [2.8, 3.5] }; // 17.0: vorm ver weg (breedte, hoogte)          // verkeer rond de speler
const GAUGE = 1.435 / 2;    // halve spoorbreedte

// ---------- netwerk ----------
// lijn (x, z, y in tegelcoördinaten) knippen tot de tegel zelf, zodat buren precies aansluiten
function clipRuns(src, T) {
  const runs = []; let run = [];
  const inside = (x, z) => x >= 0 && z >= 0 && x <= T && z <= T;
  const flush = () => { if (run.length >= 6) runs.push(run); run = []; };
  for (let i = 0; i + 5 < src.length; i += 3) {
    let ax = src[i], az = src[i + 1], ay = src[i + 2], bx = src[i + 3], bz = src[i + 4], by = src[i + 5];
    // Liang–Barsky
    let t0 = 0, t1 = 1;
    const dx = bx - ax, dz = bz - az;
    const clip = (p, q) => {
      if (p === 0) return q >= 0;
      const r = q / p;
      if (p < 0) { if (r > t1) return false; if (r > t0) t0 = r; } else { if (r < t0) return false; if (r < t1) t1 = r; }
      return true;
    };
    if (!(clip(-dx, ax) && clip(dx, T - ax) && clip(-dz, az) && clip(dz, T - az))) { flush(); continue; }
    if (t1 - t0 < 1e-6) continue; // stuk van lengte nul (punt precies op de tegelrand): geen dubbel punt (TERRANOVA 16.1)
    const p0 = [ax + dx * t0, az + dz * t0, ay + (by - ay) * t0], p1 = [ax + dx * t1, az + dz * t1, ay + (by - ay) * t1];
    if (!run.length || t0 > 0) { flush(); run.push(...p0); }
    run.push(...p1);
    if (t1 < 1) flush();
  }
  flush();
  return runs.filter(r => r.length >= 6 && Math.hypot(r[r.length - 3] - r[0], r[r.length - 2] - r[1]) > 0.3);
}

function makeEdge(id, net, pts, major) {
  const n = pts.length / 3, cum = new Float32Array(n);
  for (let i = 1; i < n; i++) cum[i] = cum[i - 1] + Math.hypot(pts[i * 3] - pts[i * 3 - 3], pts[i * 3 + 1] - pts[i * 3 - 2], pts[i * 3 + 2] - pts[i * 3 - 1]);
  const tan = (a, b) => { const dx = pts[b * 3] - pts[a * 3], dz = pts[b * 3 + 2] - pts[a * 3 + 2], l = Math.hypot(dx, dz) || 1; return [dx / l, dz / l]; };
  return { id, net, pts, cum, len: cum[n - 1], major, next: [[], []], stops: [],
    t0: tan(0, Math.min(1, n - 1)), t1: tan(Math.max(0, n - 2), n - 1) };
}
// punt op een rand op afstand d
function at(e, d, out) {
  const c = e.cum, n = c.length;
  d = Math.max(0, Math.min(e.len, d));
  let lo = 0, hi = n - 1;
  while (hi - lo > 1) { const m = (lo + hi) >> 1; if (c[m] <= d) lo = m; else hi = m; }
  const t = (d - c[lo]) / ((c[hi] - c[lo]) || 1), p = e.pts, a = lo * 3, b = hi * 3;
  out.x = p[a] + (p[b] - p[a]) * t; out.y = p[a + 1] + (p[b + 1] - p[a + 1]) * t; out.z = p[a + 2] + (p[b + 2] - p[a + 2]) * t;
  out.tx = (p[b] - p[a]); out.tz = (p[b + 2] - p[a + 2]);
  return out;
}

export class Network {
  constructor() { this.edges = new Map(); this.sig = ''; this.stops = []; this.len = { road: 0, walk: 0, tram: 0, rail: 0, major: 0 }; }
  build(tiles, T) {
    this.ver = (this.ver || 0) + 1; // 16.2: telt elke opbouw (o.a. voor de uitrijseinen)
    const edges = new Map(), stops = [], signals = [];
    for (const t of tiles.values()) {
      if (!t.paths) continue;
      t.paths.forEach((p, pi) => {
        if (p.type === 'signal') { if (p.pts[0] >= 0 && p.pts[1] >= 0 && p.pts[0] < T && p.pts[1] < T) signals.push({ x: t.ox + p.pts[0], y: p.pts[2] + 1, z: t.oz + p.pts[1] }); return; }
        if (p.type === 'railstop' || p.type === 'busstop' || p.type === 'metrostop') {
          if (p.pts[0] >= 0 && p.pts[1] >= 0 && p.pts[0] < T && p.pts[1] < T) stops.push({ kind: p.type, x: t.ox + p.pts[0], y: p.pts[2], z: t.oz + p.pts[1], name: p.name || '', trk: p.trk || 0, plat: p.plat || 0 });
          return;
        }
        const net = NET_OF[p.type]; if (!net) return;
        clipRuns(p.pts, T).forEach((r, ri) => {
          const pts = new Float32Array(r.length);
          for (let i = 0; i < r.length; i += 3) { pts[i] = t.ox + r[i]; pts[i + 1] = r[i + 2] + 1; pts[i + 2] = t.oz + r[i + 1]; }
          const id = t.key + '|' + pi + '|' + ri;
          const e = makeEdge(id, net, pts, p.type === 'carM'); e.cls = p.type; e.line = p.line || ''; edges.set(id, e);
          // Megatower Grand Central (TERRANOVA 16.1): spoornummer, wisselstraat, geen masten, vaste rijrichting
          if (p.trk) e.trk = p.trk; if (p.throat) e.throat = p.throat; if (p.noMast) e.noMast = true; if (p.run) e.runDir = p.run; if (p.gc) e.gc = p.gc;
        });
      });
    }
    // eindpunten in een raster om buren te vinden
    const grid = new Map(), C = 12;
    const put = (x, z, v) => { const k = Math.floor(x / C) + ',' + Math.floor(z / C); let l = grid.get(k); if (!l) grid.set(k, l = []); l.push(v); };
    const near = (x, z, r, f) => {
      for (let gx = Math.floor((x - r) / C); gx <= Math.floor((x + r) / C); gx++) for (let gz = Math.floor((z - r) / C); gz <= Math.floor((z + r) / C); gz++) {
        const l = grid.get(gx + ',' + gz); if (l) for (const v of l) f(v);
      }
    };
    const end = (e, k) => { const i = k ? e.pts.length - 3 : 0; return [e.pts[i], e.pts[i + 1], e.pts[i + 2]]; };
    for (const e of edges.values()) { const a = end(e, 0), b = end(e, 1); put(a[0], a[2], [e, 0]); put(b[0], b[2], [e, 1]); }
    const conns = [];
    for (const e of edges.values()) {
      if (e.net === 'road') {
        // rijstroken hebben één richting: van het einde naar het begin van een andere strook
        const [ex, ey, ez] = end(e, 1);
        near(ex, ez, 9, ([f, k]) => {
          if (k !== 0 || f === e || f.net !== 'road') return;
          const [sx, sy, sz] = end(f, 0), d = Math.hypot(sx - ex, sz - ez);
          if (d > 9) return;
          const dot = e.t1[0] * f.t0[0] + e.t1[1] * f.t0[1];
          if (dot < -0.35) return; // niet keren
          if (d < 0.8) { e.next[1].push({ e: f, dir: 1 }); return; }
          // bocht over het kruispunt: korte verbinding
          const vx = (sx - ex) / d, vz = (sz - ez) / d;
          if (vx * e.t1[0] + vz * e.t1[1] < -0.2) return; // niet achteruit
          const c = makeEdge(e.id + '>' + f.id, 'road', new Float32Array([ex, ey, ez, (ex + sx) / 2 + e.t1[0] * d * 0.2, (ey + sy) / 2, (ez + sz) / 2 + e.t1[1] * d * 0.2, sx, sy, sz]), false);
          c.conn = true; c.next[1].push({ e: f, dir: 1 });
          conns.push(c); e.next[1].push({ e: c, dir: 1 });
        });
      } else {
        // sporen en voetpaden: beide richtingen
        const R = e.net === 'walk' ? 3 : 2.2, minDot = e.net === 'walk' ? -1 : 0.8;
        for (const k of [0, 1]) {
          const [px, , pz] = end(e, k), out = k ? e.t1 : [-e.t0[0], -e.t0[1]];
          near(px, pz, R, ([f, j]) => {
            if (f === e || f.net !== e.net) return;
            if (e.trk && f.trk && e.trk !== f.trk) return; // Grand Central: geen sprong tussen twee perronsporen in de waaier
            const [qx, qy, qz] = end(f, j);
            if (Math.abs(qy - end(e, k)[1]) > 2.5) return;   // niet over verdiepingen heen koppelen (winkelcentrum, station)
            if (Math.hypot(qx - px, qz - pz) > R) return;
            const inn = j ? [-f.t1[0], -f.t1[1]] : f.t0;
            if (out[0] * inn[0] + out[1] * inn[1] < minDot) return;
            e.next[k].push({ e: f, dir: j ? -1 : 1 });
          });
        }
      }
    }
    for (const c of conns) edges.set(c.id, c);
    // haltes aan de dichtstbijzijnde rand koppelen
    const tmp = {};
    for (const s of stops) {
      const nets = s.kind === 'railstop' ? ['rail', 'tram'] : s.kind === 'metrostop' ? ['metro', 'tram', 'rail'] : ['road', 'tram'];
      for (const e of edges.values()) {
        if (!nets.includes(e.net) || e.conn) continue;
        const r = s.kind === 'railstop' || s.kind === 'metrostop' ? 16 : 10;
        if (s.kind === 'metrostop' && Math.abs(e.pts[1] - s.y) > 6) continue; // alleen sporen op dezelfde diepte
        if (s.trk && e.trk !== s.trk) continue;                                // perronspoor: alleen dat ene spoor
        if (!s.trk && e.trk) continue;
        if (Math.abs(e.pts[0] - s.x) > e.len + r || Math.abs(e.pts[2] - s.z) > e.len + r) continue;
        let bd = 1e9, bdd = 0;
        for (let d = 0; d <= e.len; d += 2) { at(e, d, tmp); const q = Math.hypot(tmp.x - s.x, tmp.z - s.z); if (q < bd) { bd = q; bdd = d; } }
        if (bd < r && bdd > 6 && bdd < e.len - 6) { e.stops.push(bdd); (e.stopNames || (e.stopNames = [])).push(s.name || (s.kind === 'railstop' ? 'Station' : 'Halte')); if (s.plat) e.stopPlat = s.plat; }
      }
    }
    // verkeerslichten: stopstreep op elke rijstrook die er vlak langs loopt
    for (const sg of signals) {
      sg.off = ((sg.x * 7 + sg.z * 13) % 40 + 40) % 40;
      for (const e of edges.values()) {
        if (e.net !== 'road' || e.conn) continue;
        if (Math.abs(e.pts[0] - sg.x) > e.len + 20 || Math.abs(e.pts[2] - sg.z) > e.len + 20) continue;
        let bd = 1e9, bdd = 0;
        for (let d = 0; d <= e.len; d += 2) { at(e, d, tmp); const q = Math.hypot(tmp.x - sg.x, tmp.z - sg.z); if (q < bd) { bd = q; bdd = d; } }
        if (bd < 14) { at(e, bdd, tmp); (e.sig || (e.sig = [])).push({ d: Math.max(0, bdd - 9), axis: Math.abs(tmp.tx) > Math.abs(tmp.tz) ? 0 : 1, sg }); }
      }
    }
    // kruisende rijstroken zonder licht: voorrang (grote weg eerst, anders van rechts)
    const segGrid = new Map(), segs = [];
    for (const e of edges.values()) {
      if (e.net !== 'road' || e.conn || e.sig) continue;
      for (let i = 0; i + 5 < e.pts.length; i += 3) {
        const sgm = { e, i, ax: e.pts[i], az: e.pts[i + 2], bx: e.pts[i + 3], bz: e.pts[i + 5], d0: e.cum[i / 3] };
        segs.push(sgm);
        const k = Math.floor((sgm.ax + sgm.bx) / 64) + ',' + Math.floor((sgm.az + sgm.bz) / 64); let l = segGrid.get(k); if (!l) segGrid.set(k, l = []); l.push(sgm);
      }
    }
    for (const [k, l] of segGrid) {
      const [gx, gz] = k.split(',').map(Number), near = [];
      for (let dz = -1; dz <= 1; dz++) for (let dx = -1; dx <= 1; dx++) { const m = segGrid.get((gx + dx) + ',' + (gz + dz)); if (m) near.push(...m); }
      for (const a of l) for (const b of near) {
        if (a.e === b.e) continue;
        const rx = a.bx - a.ax, rz = a.bz - a.az, sx = b.bx - b.ax, sz = b.bz - b.az, den = rx * sz - rz * sx;
        if (Math.abs(den) < 1e-6) continue;
        const qx = b.ax - a.ax, qz = b.az - a.az, t = (qx * sz - qz * sx) / den, u = (qx * rz - qz * rx) / den;
        if (t < 0 || t > 1 || u < 0 || u > 1) continue;
        const la = Math.hypot(rx, rz), lb = Math.hypot(sx, sz);
        const dot = (rx * sx + rz * sz) / (la * lb); if (Math.abs(dot) > 0.8) continue; // bijna evenwijdig
        // moet a voorrang geven aan b?
        const rightX = -rz / la, rightZ = rx / la, fromRight = (sx / lb) * rightX + (sz / lb) * rightZ < -0.4;
        const yieldA = (b.e.major && !a.e.major) || (b.e.major === a.e.major && fromRight);
        if (yieldA) (a.e.yields || (a.e.yields = [])).push({ d: a.d0 + t * la, o: b.e, od: b.d0 + u * lb });
      }
    }
    this.signals = signals;
    this.edges = edges; this.stops = stops;
    const L = { road: 0, walk: 0, tram: 0, rail: 0, major: 0, water: 0, sea: 0, metro: 0 };
    for (const e of edges.values()) { if (!e.conn) L[e.net] += e.len; if (e.major) L.major += e.len; }
    this.len = L;
  }
}

// ---------- voertuigen ----------
// lengte en bakken per soort (offset = afstand van de neus tot het midden van de bak)
function consist(kind, r) {
  if (kind === 'metro') {
    // vloot: helft nieuwe generatie (metro2*, js/vehicles.js), zelfde deuren
    const gen = ((r * 977) % 1) < 0.5 ? 'metro2' : 'metro';
    const s = [{ m: gen + 'Cab', len: 18, off: 9, doors: 'metroDoorsCab' }];
    const mids = r < 0.5 ? 2 : 4; let o = 18;
    for (let i = 0; i < mids; i++) { s.push({ m: gen + 'Mid', len: 18, off: o + 9, doors: 'metroDoorsMid' }); o += 18; }
    s.push({ m: gen + 'Cab', len: 18, off: o + 9, flip: true, doors: 'metroDoorsCab' });
    return { secs: s, L: o + 18 };
  }
  if (kind === 'tram') {
    const gen = ((r * 677) % 1) < 0.5 ? 'tram2' : 'tram';
    const s = [{ m: gen + 'Cab', len: 7.6, off: 3.8, doors: 'tramDoorsCab' }];
    const mids = r < 0.5 ? 2 : 3;
    let o = 7.6;
    for (let i = 0; i < mids; i++) { s.push({ m: gen + 'Mid', len: 7.0, off: o + 3.5, doors: 'tramDoorsMid' }); o += 7.0; }
    s.push({ m: gen + 'Cab', len: 7.6, off: o + 3.8, flip: true, doors: 'tramDoorsCab' });
    return { secs: s, L: o + 7.6 };
  }
  if (kind === 'train') {
    const ice = r < 0.5, s = [];
    if (ice) {
      s.push({ m: 'iceHead', len: 20.5, off: 10.25 });
      let o = 20.5; const n = 5 + Math.floor(r * 6);
      for (let i = 0; i < n; i++) { s.push({ m: 'iceCoach', len: 26.4, off: o + 13.2 }); o += 26.4; }
      s.push({ m: 'iceHead', len: 20.5, off: o + 10.25, flip: true });
      return { secs: s, L: o + 20.5, ice: true };
    }
    s.push({ m: 'regioCab', len: 26.8, off: 13.4 });
    let o = 26.8; const n = 2 + Math.floor(r * 4);
    for (let i = 0; i < n; i++) { s.push({ m: 'regioCoach', len: 26.8, off: o + 13.4 }); o += 26.8; }
    return { secs: s, L: o };
  }
  if (kind === 'bus') {
    // vloot: stadsbussen, gelede bussen (scharnier volgt de bocht: elke wagen heeft zijn eigen as), elektrische bussen,
    // touringcars en buurtbussen; deuren gaan open aan de halte
    if (r < 0.3) return { secs: [{ m: 'busArtF', len: 11, off: 5.5, doors: 'busArtFDoors' }, { m: 'busArtR', len: 7, off: 11.6 + 3.5, doors: 'busArtRDoors' }], L: 18.6 };
    const m = r < 0.4 ? 'busNew' : r < 0.5 ? 'busElec' : r < 0.56 ? 'busCoach' : r < 0.62 ? 'busMini' : r < 0.7 ? 'busDD' : r < 0.78 ? 'busRegio' : 'busCity', len = { busNew: 12, busElec: 12, busCoach: 13, busMini: 8, busCity: 12, busDD: 11.5, busRegio: 12.5 }[m];
    return { secs: [{ m, len, off: len / 2, doors: m + 'Doors' }], L: len };
  }
  const cars = ['sedan', 'sedan', 'hatch', 'hatch', 'suv', 'van', 'taxi', 'sedan', 'suv', 'hatch'];
  // af en toe hulpdiensten met zwaailichten
  const em = r < 0.015 ? 'police' : r < 0.025 ? 'ambulance' : r < 0.032 ? 'fire' : null;
  const m = em || cars[Math.floor(r * cars.length)], len = { sedan: 4.6, hatch: 4.0, suv: 4.7, van: 5.1, taxi: 4.7, police: 4.8, ambulance: 5.8, fire: 9 }[m];
  if (em) return { secs: [{ m, len, off: len / 2, beacon: em === 'police' ? 'Car' : em === 'ambulance' ? 'Van' : 'Truck' }], L: len, emergency: em };
  return { secs: [{ m, len, off: len / 2 }], L: len };
}
const MAX = { police: 12, ambulance: 8, fire: 6, beaconCarL: 12, beaconCarR: 12, beaconVanL: 8, beaconVanR: 8, beaconTruckL: 6, beaconTruckR: 6, metroCab: 24, metroMid: 48, metro2Cab: 24, metro2Mid: 48, tram2Cab: 40, tram2Mid: 60, busNew: 24, busNewDoors: 24, metroDoorsCab: 24, metroDoorsMid: 48, metroLeaf: 900, sedan: 160, hatch: 140, suv: 100, van: 60, taxi: 40, bus: 30, tramCab: 40, tramMid: 60, busCity: 24, busElec: 24, busArtF: 16, busArtR: 16, busCoach: 8, busMini: 10, busDD: 10, busRegio: 10, busDDDoors: 10, busRegioDoors: 10, busCityDoors: 24, busElecDoors: 24, busArtFDoors: 16, busArtRDoors: 16, busCoachDoors: 8, busMiniDoors: 10, tramDoorsCab: 40, tramDoorsMid: 60, iceHead: 16, iceCoach: 60, regioCab: 12, regioCoach: 40 };
const SPEED = { car: 13, bus: 10, tram: 11, train: 22, walk: 1.35, ship: 6, metro: 17 };
// geplande rijsnelheid tussen twee haltes (zonder halteertijd), voor de gemeten vertraging (TERRANOVA 16)
export const PLAN_SPEED = { bus: 7.5, tram: 8.5, metro: 14, train: 18 };

export class Traffic {
  // haltes en verkeerslichten van het netwerk (voor het busdashboard en de wachtenden aan bushaltes)
  get stops() { return this.net ? this.net.stops : []; }
  get signals() { return this.net ? this.net.signals : []; }
  constructor(scene, ground) {
    this.scene = scene; this.G = ground;
    this.net = new Network();
    this.agents = [];
    this.lastBuild = -1e9; this.dirty = true;
    this.trips = new Trips(); // ritten met vaste identiteit en bezetting (js/ovtrips.js)
    this.models = buildModels();
    this.group = new THREE.Group();
    scene.add(this.group);
    this.mats = {
      paint: new THREE.MeshBasicMaterial({ vertexColors: true }),
      trim: new THREE.MeshBasicMaterial({ vertexColors: true }),
      light: new THREE.MeshBasicMaterial({ vertexColors: true }),
      win: new THREE.MeshBasicMaterial({ vertexColors: true, transparent: true, opacity: 0.35, depthWrite: false }), // ruiten: doorzichtig
      rail: new THREE.MeshBasicMaterial({ vertexColors: true }),
    };
    this.meshes = {};
    for (const [k, max] of Object.entries(MAX)) {
      const parts = this.models[k], set = {};
      for (const kind of ['paint', 'trim', 'light', 'win', 'trimLo']) {
        if (!parts[kind]) continue;
        const m = new THREE.InstancedMesh(parts[kind], this.mats[kind === 'trimLo' ? 'trim' : kind], max);
        m.count = 0; m.frustumCulled = false;
        if (kind === 'paint' || kind === 'trim' || kind === 'trimLo') m.instanceColor = new THREE.InstancedBufferAttribute(new Float32Array(max * 3).fill(1), 3);
        this.group.add(m); set[kind] = m;
      }
      this.meshes[k] = { set, n: 0, max, nHi: 0, nLo: 0 }; // nHi/nLo: aantal met en zonder interieur (LOD)
    }
    // mensen: losse lichaamsdelen (armen en benen bewegen)
    const P = this.models.person, PMAX = 320;
    this.people = {};
    for (const k of ['leg', 'arm', 'torso', 'head', 'hair', 'shoe']) {
      const cnt = k === 'leg' || k === 'arm' || k === 'shoe' ? PMAX * 2 : PMAX;
      const m = new THREE.InstancedMesh(P[k], k === 'shoe' ? this.mats.trim : this.mats.paint, cnt);
      m.count = 0; m.frustumCulled = false;
      if (k !== 'shoe') m.instanceColor = new THREE.InstancedBufferAttribute(new Float32Array(cnt * 3).fill(1), 3);
      this.group.add(m); this.people[k] = m;
    }
    this.PMAX = PMAX;
    this.rail = null;
    this.m4 = new THREE.Matrix4(); this.m4b = new THREE.Matrix4(); this.tmpM = new THREE.Matrix4(); this.q = new THREE.Quaternion(); this.e = new THREE.Euler(0, 0, 0, 'YXZ');
    this.v = new THREE.Vector3(); this.s = new THREE.Vector3(1, 1, 1); this.c = new THREE.Color();
    this.tmpA = {}; this.tmpB = {}; this.clock = 0;
    this.parked = [];   // auto's die de speler zelf bestuurt of liet staan

  }

  // tegels geladen of weg: netwerk opnieuw maken (de voertuigen blijven waar ze zijn)
  rebuild(tiles, player) { this.tiles = tiles; this.dirty = true; this.player = player; }
  realBuild() {
    const T = this.tiles.values().next().value?.w?.size || 128;
    this.net.build(this.tiles, T);
    const E = this.net.edges;
    // voertuigen op randen die niet meer bestaan: weg
    for (const a of this.agents) {
      if (a.parked) continue; // busremise: eigen randen buiten het net
      if (!E.has(a.route[0].e.id)) { a.dead = true; a.why = 'net'; continue; }
      const keep = [];
      for (const r of a.route) { if (!E.has(r.e.id)) break; keep.push({ e: E.get(r.e.id), dir: r.dir }); }
      a.route = keep;
    }
    this.sweepDead();
    this.buildRails();
  }

  // ---------- spoor in 3D: rails, dwarsliggers, bovenleiding, masten ----------
  buildRails() {
    const list = [...this.net.edges.values()].filter(e => (e.net === 'rail' || e.net === 'tram') && !e.conn);
    const sig = list.map(e => e.id).sort().join(';');
    if (sig === this.railSig) return;
    this.railSig = sig;
    if (this.rail) { for (const o of this.rail) { this.group.remove(o); o.geometry.dispose(); } }
    this.rail = [];
    if (!list.length) return;
    const pos = [], col = [], sleepers = [], masts = [], wires = [];
    const quad = (a, b, c, d, rgb) => { pos.push(...a, ...b, ...c, ...a, ...c, ...d); for (let i = 0; i < 6; i++) col.push(...rgb); };
    const tmp = {};
    for (const e of list) {
      const train = e.net === 'rail', top = train ? 0.2 : 0.03, wireH = train ? 5.7 : 5.9;
      const step = 2;
      let prev = null;
      for (let d = 0; d <= e.len + 0.01; d += step) {
        at(e, Math.min(d, e.len), tmp);
        const l = Math.hypot(tmp.tx, tmp.tz) || 1, nx = -tmp.tz / l, nz = tmp.tx / l;
        const cur = { x: tmp.x, y: tmp.y, z: tmp.z, nx, nz };
        if (prev) {
          for (const side of [1, -1]) for (const [o0, o1] of [[GAUGE - 0.04, GAUGE + 0.04]]) {
            const A = (p, o, h) => [p.x + p.nx * o * side, p.y + h, p.z + p.nz * o * side];
            quad(A(prev, o0, top), A(cur, o0, top), A(cur, o1, top), A(prev, o1, top), [0.78, 0.79, 0.8]);            // bovenkant (blank)
            quad(A(prev, o0, top - 0.16), A(cur, o0, top - 0.16), A(cur, o0, top), A(prev, o0, top), [0.36, 0.3, 0.26]); // zijkant (roest)
            quad(A(prev, o1, top), A(cur, o1, top), A(cur, o1, top - 0.16), A(prev, o1, top - 0.16), [0.36, 0.3, 0.26]);
          }
          wires.push(prev.x, prev.y + wireH, prev.z, cur.x, cur.y + wireH, cur.z);
        }
        prev = cur;
      }
      if (train) for (let d = 0.3; d < e.len; d += 0.65) { at(e, d, tmp); sleepers.push(tmp.x, tmp.y, tmp.z, Math.atan2(tmp.tx, tmp.tz)); }
      const every = train ? 55 : 38;
      if (!e.noMast) for (let d = every / 2; d < e.len; d += every) { at(e, d, tmp); masts.push(tmp.x, tmp.y, tmp.z, Math.atan2(tmp.tx, tmp.tz), wireH); }
    }
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
    g.setAttribute('color', new THREE.Float32BufferAttribute(col, 3));
    const rails = new THREE.Mesh(g, this.mats.rail); rails.frustumCulled = false;
    this.rail.push(rails);
    const wg = new THREE.BufferGeometry(); wg.setAttribute('position', new THREE.Float32BufferAttribute(wires, 3));
    this.wireMat = this.wireMat || new THREE.LineBasicMaterial({ color: 0x2a2a2a });
    const wl = new THREE.LineSegments(wg, this.wireMat); wl.frustumCulled = false; this.rail.push(wl);
    const box = (w, h, l, color) => { const b = new THREE.BoxGeometry(w, h, l); const c = new THREE.Color(color), n = b.attributes.position.count, a = new Float32Array(n * 3); for (let i = 0; i < n; i++) { const s = b.attributes.normal.getY(i) > 0.5 ? 1 : 0.75; a[i * 3] = c.r * s; a[i * 3 + 1] = c.g * s; a[i * 3 + 2] = c.b * s; } b.setAttribute('color', new THREE.BufferAttribute(a, 3)); return b; };
    if (sleepers.length) {
      const n = sleepers.length / 4, im = new THREE.InstancedMesh(box(2.6, 0.16, 0.26, 0x8f8a82), this.mats.rail, n);
      for (let i = 0; i < n; i++) {
        this.e.set(0, sleepers[i * 4 + 3], 0); this.q.setFromEuler(this.e);
        this.v.set(sleepers[i * 4], sleepers[i * 4 + 1] + 0.08, sleepers[i * 4 + 2]); this.s.set(1, 1, 1);
        im.setMatrixAt(i, this.m4.compose(this.v, this.q, this.s));
      }
      im.frustumCulled = false; this.rail.push(im);
    }
    if (masts.length) {
      const n = masts.length / 5;
      const mg = box(0.22, 1, 0.22, 0x6e7378); mg.translate(0, 0.5, 0);
      const ag = box(1, 0.1, 0.1, 0x6e7378); ag.translate(-0.5, 0, 0);
      const mm = new THREE.InstancedMesh(mg, this.mats.rail, n), am = new THREE.InstancedMesh(ag, this.mats.rail, n);
      for (let i = 0; i < n; i++) {
        const [x, y, z, yaw, h] = masts.slice(i * 5, i * 5 + 5);
        const nx = Math.cos(yaw), nz = -Math.sin(yaw); // zijkant van het spoor
        this.e.set(0, yaw, 0); this.q.setFromEuler(this.e);
        this.v.set(x + nx * 3.2, y, z + nz * 3.2); this.s.set(1, h + 0.6, 1);
        mm.setMatrixAt(i, this.m4.compose(this.v, this.q, this.s));
        this.v.y = y + h + 0.3; this.s.set(3.3, 1, 1);
        am.setMatrixAt(i, this.m4.compose(this.v, this.q, this.s));
      }
      mm.frustumCulled = am.frustumCulled = false;
      this.rail.push(mm, am);
    }
    for (const o of this.rail) this.group.add(o);
  }

  // ---------- Megatower Grand Central: treindienstleiding (TERRANOVA 16.1) ----------
  // Een wisselstraat (e.throat) mag door één voertuig tegelijk bereden worden; een perronspoor (e.trk) wordt
  // gereserveerd van het binnenrijden tot het vertrek. Binnenkomende voertuigen krijgen het vrije spoor dat het langst
  // ongebruikt bleef, zodat alle perronsporen aan bod komen. Zo kruisen er geen voertuigen in de waaier.
  gcLockMap() { return this.gcLock || (this.gcLock = new Map()); }
  gcResMap() { return this.gcRes || (this.gcRes = new Map()); }
  gcHolds(id, a) { const h = this.gcLockMap().get(id); return h && h !== a && !h.dead && (h.route.some(r => r.e.throat === id) || (h.gcPick && h.gcPick.e.throat === id)) ? h : null; }
  gcTaken(trk, a) { const h = this.gcResMap().get(trk); return !!(h && h !== a && !h.dead && h.gcTrk === trk); }
  gcPickNext(a, opts) {
    const th = opts.filter(o => o.e.throat); if (!th.length) return null;
    const id = th[0].e.throat; if (this.gcHolds(id, a)) return null;
    const cur = a.route[0].e, res = this.gcResMap();
    let pick;
    if (cur.trk) { pick = th[0]; if (res.get(cur.trk) === a) res.delete(cur.trk); a.gcTrk = null; } // vertrek van het perron
    else {
      const free = th.filter(o => o.e.trk && !this.gcTaken(o.e.trk, a));
      if (!free.length) return null;
      const last = this.gcLast || (this.gcLast = new Map());
      free.sort((p, q) => (last.get(p.e.trk) || -1) - (last.get(q.e.trk) || -1) || (p.e.trk - q.e.trk));
      pick = free[0];
      // 16.2: treinen hebben een gepland perronspoor (js/raillines.js); eerst dat, dan een ander spoor van de lijn
      if (a.kind === 'train' && th.some(o => o.e.trk >= 1 && o.e.trk <= 22)) {
        const St = this.gcStats || (this.gcStats = { gepland: 0, opGepland: 0, andereLijnspoor: 0, anderSpoor: 0 });
        if (a.gcPlan == null) { const dir = trackDir(th.find(o => o.e.trk >= 1 && o.e.trk <= 22).e.trk), seq = this.gcSeq || (this.gcSeq = {}), k = (a.line || 'IC') + dir; a.gcPlan = plannedTrack(a.line || 'IC', dir, seq[k] = (seq[k] ?? -1) + 1); St.gepland++; }
        const own = trainLine(a.line || 'IC').tracks[trackDir(a.gcPlan)];
        pick = free.find(o => o.e.trk === a.gcPlan) || free.find(o => own.includes(o.e.trk)) || pick;
        if (pick.e.trk === a.gcPlan) St.opGepland++; else if (own.includes(pick.e.trk)) St.andereLijnspoor++; else St.anderSpoor++;
        a.gcSpoorwijziging = pick.e.trk !== a.gcPlan;
      }
      if (a.gcTrk && res.get(a.gcTrk) === a) res.delete(a.gcTrk);
      res.set(pick.e.trk, a); a.gcTrk = pick.e.trk; last.set(pick.e.trk, (this.clock || 0) + Math.random() * 0.01);
      (this.gcUsed || (this.gcUsed = new Set())).add(pick.e.trk);
    }
    this.gcLockMap().set(id, a);
    return pick;
  }
  // 16.2: uitrijseinen (lijst bij elke opbouw van het net vernieuwd) en hun stand uit de treindienstleiding
  gcSignals() {
    if (!this.net) return [];
    const sigKey = this.net.ver + ':' + this.net.edges.size;
    if (!this.gcSigs || this.gcSigsKey !== sigKey) {
      this.gcSigsKey = sigKey; this.gcSigs = []; const seenTrk = new Set();
      for (const e of this.net.edges.values()) {
        if (!e.trk || !e.gc || e.len < 8) continue;
        const dir0 = this.runDir(e), nx0 = e.next && e.next[dir0 > 0 ? 1 : 0]; if (!nx0 || !nx0.some(n => n.e.throat) || seenTrk.has(e.trk)) continue; seenTrk.add(e.trk); // alleen het stuk vóór de uitrijwisselstraat
        const tmp = {}, dir = dir0, d = dir > 0 ? e.len - 4 : 4; at(e, d, tmp); const tl = Math.hypot(tmp.tx, tmp.tz) || 1, nx = -tmp.tz / tl * dir, nz = tmp.tx / tl * dir;
        this.gcSigs.push({ e, trk: e.trk, x: tmp.x + nx * 2.1, y: tmp.y, z: tmp.z + nz * 2.1 });
      }
    }
    return this.gcSigs;
  }
  gcSignalStates() {
    const S = this.gcSignals(), occ = new Map();
    for (const a of this.agents) if (!a.dead && a.route[0] && a.route[0].e.trk) occ.set(a.route[0].e, a);
    for (const g of S) { const a = occ.get(g.e); g.state = a && a.gcPick ? 'groen' : 'rood'; }
    return S;
  }
  // aan welke kant ligt het perron? (de deuren gaan alleen daar open) — gemeten in de blokken naast het voertuig
  platformSide(a) {
    if (!this.solidAt || a.kind === 'car') return null;
    const h = this.behind(a, a.L / 2, {}), b = this.behind(a, a.L / 2 + 2, {}), dx = h.x - b.x, dz = h.z - b.z, l = Math.hypot(dx, dz) || 1;
    const rx = dz / l, rz = -dx / l, half = a.kind === 'metro' ? 1.4 : a.kind === 'tram' ? 1.2 : 1.28;
    const hit = (sg) => { for (const o of [half + 0.6, half + 1.1]) for (const dy of [0, 1]) if (this.solidAt(Math.floor(h.x + rx * o * sg), Math.floor(h.y + dy), Math.floor(h.z + rz * o * sg))) return true; return false; };
    const r = hit(1), l2 = hit(-1);
    if (r === l2) return null; // beide of geen: beide kanten open
    return r ? [rx, rz] : [-rx, -rz];
  }
  // ---------- agenten ----------
  spawn(kind, player, far) {
    const net = kind === 'walk' ? 'walk' : kind === 'tram' ? 'tram' : kind === 'train' ? 'rail' : kind === 'ship' ? 'ship' : kind === 'metro' ? 'metro' : 'road';
    const cand = [];
    let total = 0;
    for (const e of this.net.edges.values()) {
      if ((net === 'ship' ? (e.net !== 'water' && e.net !== 'sea') : e.net !== net) || e.conn || e.len < 8) continue;
      if (e.throat) continue;                                                       // niet in een wisselstraat (Grand Central)
      if (e.trk && this.gcTaken(e.trk)) continue;                                    // perronspoor al bezet
      if (kind === 'bus' && this.net.len.major > 300 && !e.major) continue;
      if (kind === 'bus' && this.busLinesOnly && !(e.line && e.line[0] === 'B')) continue; // vaste buslijnen (Megatower City)
      if (kind === 'car' && e.cls === 'boat') continue;
      const mx = e.pts[Math.floor(e.pts.length / 6) * 3], mz = e.pts[Math.floor(e.pts.length / 6) * 3 + 2];
      const dd = Math.hypot(mx - player.x, mz - player.z);
      if (dd > RANGE || (far && dd < 160)) continue;
      cand.push(e); total += e.len;
    }
    if (!cand.length) return null;
    let r = Math.random() * total, e = cand[0];
    for (const c of cand) { r -= c.len; if (r <= 0) { e = c; break; } }
    let nearD = null; // eigen auto: op het dichtste stuk weg, op de dichtste plek
    if (this.spawnNearPos) { let bd = 1e18; for (const c of cand) for (let i = 0; i < c.pts.length; i += 3) { const d = (c.pts[i] - player.x) ** 2 + (c.pts[i + 2] - player.z) ** 2; if (d < bd) { bd = d; e = c; nearD = c.cum[i / 3]; } } }
    let rr = Math.random();
    if (kind === 'ship') {
      const type = shipTypeFor(e.cls, rr), T = SHIP_TYPES[type];
      if (T.L > e.len + 200 && !T.small) return null;
      const a = { kind, shipType: type, L: T.L, secs: [], route: [{ e, dir: Math.random() < 0.5 ? 1 : -1 }], v: 0, wait: 0, r: rr, color: 0, phase: 0, vmax: T.speed };
      a.d = a.route[0].dir > 0 ? Math.min(e.len, T.L) : Math.max(0, e.len - T.L);
      if (a.L > e.len) this.extendBack(a);
      for (const b of this.agents) if (b.kind === 'ship' && b.route[0].e === e && Math.abs(b.d - a.d) < a.L + b.L) return null;
      this.agents.push(a); return a;
    }
    // TERRANOVA 17.0: lijn van een trein vooraf (perronspoor → lijn, anders volgens het aandeel); het model volgt de lijn
    const tLine = kind === 'train' && (!e.line || e.line === 'IC') ? (e.trk >= 1 && e.trk <= 22 ? lineOfTrack(e.trk) : pickTrainLine(Math.random())) : null;
    if (tLine) rr = trainLine(tLine).model === 'ice' ? rr * 0.49 : 0.5 + rr * 0.49;
    const a = { kind, ...(kind === 'walk' ? { L: 0.5 } : consist(kind, rr)), route: [{ e, dir: kind === 'car' || kind === 'bus' ? 1 : (kind === 'metro' || kind === 'tram' || kind === 'train') ? this.runDir(e) : Math.random() < 0.5 ? 1 : -1 }], v: 0, wait: 0, r: rr,
      color: kind === 'car' ? ({ taxi: 0xf1c40f, police: 0xf4f6fa, ambulance: 0xf4f4f0, fire: 0xc8102e }[consist(kind, rr).secs[0].m] ?? CAR_COLORS[Math.floor(Math.random() * CAR_COLORS.length)])
        : kind === 'bus' ? BUS_COLORS[Math.floor(Math.random() * BUS_COLORS.length)]
        : kind === 'tram' ? TRAM_COLORS[Math.floor(rr * 7) % TRAM_COLORS.length]
        : kind === 'train' ? 0xffffff : 0, phase: Math.random() * 10 };
    if (kind === 'train') a.color = a.ice ? 0xf4f4f2 : 0xc8102e;
    if (kind === 'bus' && e.line && e.line[0] === 'B') a.line = e.line;
    if ((kind === 'tram' || kind === 'train') && e.line) a.line = e.line;
    if (kind === 'train' && tLine) { a.line = tLine; const TL = trainLine(tLine); if (TL.id !== 'IC') a.color = parseInt(TL.color.slice(1), 16); if (e.trk >= 1 && e.trk <= 22) a.gcPlan = e.trk; } // 16.2: Intercity of Sprinter // lijn van het spoor (bv. T1, IC): reizigers en planner gebruiken dezelfde naam
    if (kind === 'metro') { a.line = e.line || ('M' + (1 + Math.floor(rr * 6))); let h = 0; for (const ch of a.line) h = (h * 31 + ch.charCodeAt(0)) >>> 0; a.color = METRO_COLORS[h % METRO_COLORS.length]; }
    if (kind === 'walk') {
      a.shirt = SHIRTS[Math.floor(Math.random() * SHIRTS.length)]; a.pants = PANTS[Math.floor(Math.random() * PANTS.length)];
      a.skin = SKIN[Math.floor(Math.random() * SKIN.length)]; a.hair = HAIR[Math.floor(Math.random() * HAIR.length)];
      a.size = 0.9 + Math.random() * 0.2; a.side = (Math.random() - 0.5) * 1.6;
    }
    const dir = a.route[0].dir;
    // lange voertuigen: zo plaatsen dat ze passen
    const need = Math.min(e.len - 1, a.L + 2);
    a.d = dir > 0 ? need + Math.random() * Math.max(0, e.len - need) : e.len - need - Math.random() * Math.max(0, e.len - need);
    if (nearD !== null) a.d = Math.max(need, Math.min(e.len, nearD));
    if (a.L > e.len) this.extendBack(a);
    // niet bovenop een ander voertuig
    if (kind !== 'walk') for (const b of this.agents) if (b.route[0].e === e && Math.abs(b.d - a.d) < a.L + b.L) return null;
    a.v = SPEED[kind] * 0.6;
    // Grand Central: wie met een deel van de trein in een wisselstraat verschijnt, moet die vrij hebben en vergrendelt ze
    if (a.route.some(r => r.e.throat)) { if (a.route.some(r => r.e.throat && this.gcHolds(r.e.throat, a))) return null; for (const r of a.route) if (r.e.throat) this.gcLockMap().set(r.e.throat, a); }
    if (e.trk) { if (this.gcTaken(e.trk, a)) return null; this.gcResMap().set(e.trk, a); a.gcTrk = e.trk; }
    this.agents.push(a);
    if (kind === 'bus' || kind === 'tram' || kind === 'metro' || kind === 'train') {
      const dest = this.terminus(a);
      this.trips.assign(a, { clock: this.clock || 0, period: this.period || 'dal', line: a.line || (dest ? '→ ' + dest : null), dir: a.route[0].dir * (a.line ? 1 : 0), dest });
    }
    return a;
  }
  // voertuigen die verdwijnen: hun rit blijft bewaard (buiten beeld) of eindigt (uit dienst)
  sweepDead() {
    for (const a of this.agents) if (a.dead && a.trip) {
      if (a.retired) { a.trip.state = 'einde dienst'; this.trips.trips.delete(a.trip.id); a.trip = null; continue; }
      const h = this.behind(a, 0, this.tmpA || (this.tmpA = {})); a.hx = h.x; a.hz = h.z; this.trips.release(a, this.clock || 0);
    }
    this.trips.prune(this.clock || 0);
    this.agents = this.agents.filter(a => !a.dead);
  }
  // vaste rijrichting op een spoor van een dubbelspoor (metro, tram, trein): het andere spoor ligt altijd links van
  // de rijrichting. Zonder buurspoor (enkelspoor) willekeurig. Vroeger willekeurig: tegenliggers op hetzelfde spoor
  // konden elkaar dan voorgoed blokkeren.
  runDir(e) {
    if (e.runDir) return e.runDir;
    const P = e.pts, n = P.length / 3, i = Math.floor(n / 2) * 3, j = Math.min(n - 1, Math.floor(n / 2) + 1) * 3, i0 = j === i ? i - 3 : i;
    const mx = P[i], mz = P[i + 2], tx = P[j] - P[i0], tz = P[j + 2] - P[i0 + 2], tl = Math.hypot(tx, tz) || 1;
    let best = null, bd = 16;
    for (const o of this.net.edges.values()) {
      if (o === e || o.net !== e.net) continue;
      for (let k = 0; k < o.pts.length; k += 3) {
        const dx = o.pts[k] - mx, dz = o.pts[k + 2] - mz, dy = Math.abs(o.pts[k + 1] - P[i + 1]), d = Math.hypot(dx, dz);
        if (d > 1.5 && d < bd && dy < 3) { const ox = o.pts[Math.min(o.pts.length - 3, k + 3)] - o.pts[Math.max(0, k - 3)], oz = o.pts[Math.min(o.pts.length - 1, k + 5)] - o.pts[Math.max(2, k - 1)]; if (Math.abs(ox * tx + oz * tz) / ((Math.hypot(ox, oz) || 1) * tl) > 0.9) { bd = d; best = [dx, dz]; } }
      }
    }
    e.runDir = best ? ((tx * best[1] - tz * best[0]) > 0 ? 1 : -1) : (Math.random() < 0.5 ? 1 : -1);
    return e.runDir;
  }
  // een auto op de dichtste weg bij de speler (eigen Zenvo)
  spawnNear(kind, player) { this.spawnNearPos = true; try { return this.spawn(kind, player, false); } finally { this.spawnNearPos = false; } }
  // route naar achteren aanvullen (bij het plaatsen van lange treinen)
  extendBack(a) {
    let got = (a.route[0].dir > 0 ? a.d : a.route[0].e.len - a.d);
    while (got < a.L + 5 && a.route.length < 30) {
      const last = a.route[a.route.length - 1];
      const k = last.dir > 0 ? 0 : 1; // het begin van deze rand
      const opts = last.e.next[k];
      if (!opts.length) break;
      const o = opts[0];
      a.route.push({ e: o.e, dir: -o.dir });
      got += o.e.len;
    }
  }
  // positie op afstand s achter de neus
  behind(a, s, out) {
    const r0 = a.route[0];
    let d = r0.dir > 0 ? a.d - s : a.d + s;
    if (d >= 0 && d <= r0.e.len) return at(r0.e, d, out), out.dir = r0.dir, out;
    s -= r0.dir > 0 ? a.d : r0.e.len - a.d;
    for (let i = 1; i < a.route.length; i++) {
      const r = a.route[i];
      if (s <= r.e.len) { at(r.e, r.dir > 0 ? r.e.len - s : s, out); out.dir = r.dir; return out; }
      s -= r.e.len;
    }
    const r = a.route[a.route.length - 1];
    at(r.e, r.dir > 0 ? 0 : r.e.len, out); out.dir = r.dir;
    return out;
  }
  choose(a, opts) {
    if (opts.length === 1) return opts[0];
    if (a.player) {
      // wissel: de speler kiest links, rechtdoor of rechts
      const cur = a.route[0], out = cur.dir > 0 ? cur.e.t1 : [-cur.e.t0[0], -cur.e.t0[1]];
      const info = opts.map(o => { const inn = o.dir > 0 ? o.e.t0 : [-o.e.t1[0], -o.e.t1[1]]; return { o, dot: out[0] * inn[0] + out[1] * inn[1], side: out[0] * inn[1] - out[1] * inn[0] }; });
      info.sort((x, y) => y.dot - x.dot);
      const pref = a.switchPref || 'straight';
      if (pref === 'left') return info.reduce((m, i) => (i.side < m.side ? i : m)).o;
      if (pref === 'right') return info.reduce((m, i) => (i.side > m.side ? i : m)).o;
      return info[0].o;
    }
    const cur = a.route[0];
    const out = cur.dir > 0 ? cur.e.t1 : [-cur.e.t0[0], -cur.e.t0[1]];
    const score = (o) => { const inn = o.dir > 0 ? o.e.t0 : [-o.e.t1[0], -o.e.t1[1]]; return out[0] * inn[0] + out[1] * inn[1]; };
    if (a.kind === 'walk') return opts[Math.floor(Math.random() * opts.length)];
    const sorted = opts.slice().sort((x, y) => score(y) - score(x));
    const straightP = a.kind === 'train' || a.kind === 'tram' ? 0.85 : a.kind === 'bus' ? 0.75 : 0.55;
    // vaste buslijn: op de laan van de lijn blijven (rechtdoor of de verbinding naar hetzelfde lijnstuk)
    if (a.kind === 'bus' && a.line && a.line[0] === 'B') { const on = sorted.find(o => o.e.line === a.line || (o.e.conn && o.e.next[1].some(n => n.e.line === a.line))); if (on) return on; }
    // tram met een lijn: op het spoor van die lijn blijven (zoals in de dienstregeling van de planner)
    if (a.kind === 'tram' && a.line) { const on = sorted.find(o => o.e.line === a.line || (o.e.conn && o.e.next[1].some(n => n.e.line === a.line))); if (on) return on; }
    if (a.kind === 'bus') { const maj = sorted.find(o => o.e.major || (o.e.conn && o.e.next[1][0]?.e.major)); if (maj && Math.random() < 0.8) return maj; }
    return Math.random() < straightP ? sorted[0] : sorted[1 + Math.floor(Math.random() * (sorted.length - 1))];
  }
  reverse(a) {
    // de staart wordt de neus
    const tail = this.behind(a, a.L, this.tmpA);
    let s = a.L, idx = 0;
    const r0 = a.route[0];
    let rem = r0.dir > 0 ? a.d : r0.e.len - a.d;
    if (s > rem) { s -= rem; idx = 1; while (idx < a.route.length - 1 && s > a.route[idx].e.len) { s -= a.route[idx].e.len; idx++; } }
    const nr = a.route.slice(0, idx + 1).reverse().map(r => ({ e: r.e, dir: -r.dir }));
    const ne = nr[0].e;
    let best = 0, bd = 1e9;
    for (let d = 0; d <= ne.len; d += 0.5) { at(ne, d, this.tmpB); const q = Math.hypot(this.tmpB.x - tail.x, this.tmpB.z - tail.z); if (q < bd) { bd = q; best = d; } }
    a.route = nr; a.d = best; a.lastStop = null;
  }
  // gemeten vertraging (TERRANOVA 16): per rit, van aankomst tot aankomst aan de volgende halte, t.o.v. de geplande
  // tijd (afgelegde weg / geplande rijsnelheid + geplande halteertijd). Alleen wat echt gereden is sinds de rit in
  // beeld kwam; daarvoor is de vertraging 'niet beschikbaar'. Positief = te laat, negatief = te vroeg.
  get arrAgent() { return this._arrAgent || (this._arrAgent = new WeakMap()); }
  measureDelay(a) {
    const T = a.trip, now = this.clock || 0; if (!T || !PLAN_SPEED[a.kind]) return;
    if (T.arrClock != null && this.arrAgent.get(T) === a && (a.odo || 0) > T.arrOdo) {
      const run = a.odo - T.arrOdo, plan = run / PLAN_SPEED[a.kind] + (T.planDwell || 0), act = now - T.arrClock;
      if (act > 0 && act < 3600 && run < 8000) { T.delay = Math.round((T.delay || 0) + act - plan); T.measured = (T.measured || 0) + 1; T.lastSeg = { m: Math.round(run), gepland_s: Math.round(plan), echt_s: Math.round(act) }; }
    }
    T.arrClock = now; T.arrOdo = a.odo || 0; this.arrAgent.set(T, a); // geen verwijzing in de rit zelf (die gaat naar JSON)
    T.planDwell = DWELL[this.period || 'dal'][a.kind] ?? 12;
  }
  move(a, dist) {
    let guard = 0;
    a.odo = (a.odo || 0) + Math.abs(dist); // afgelegde weg (voor de gemeten vertraging)
    for (;;) {
      const r = a.route[0], e = r.e;
      a.d += r.dir * dist; dist = 0;
      if (a.d >= 0 && a.d <= e.len) break;
      if (++guard > 20) { a.d = Math.max(0, Math.min(e.len, a.d)); break; }
      const over = r.dir > 0 ? a.d - e.len : -a.d;
      const k = r.dir > 0 ? 1 : 0;
      const opts = e.next[k];
      if (!opts.length) {
        a.d = r.dir > 0 ? e.len : 0;
        if (a.player) { a.v = 0; a.endOfLine = true; return; }
        if (a.passenger && (a.kind === 'car' || a.kind === 'bus')) { a.v = 0; a.wait = 3; a.reverseAfter = true; return; } // met passagier: keren
        if (a.kind === 'car' || a.kind === 'bus') { a.dead = true; a.why = 'eind weg'; return; }
        if (a.kind === 'walk') { r.dir = -r.dir; return; }
        // einde van het geladen net ver van de speler: uit beeld (de rit blijft bewaard, js/ovtrips.js) in plaats van
        // op hetzelfde spoor terug te rijden (dat gaf tegenliggers op één spoor die elkaar blokkeerden)
        if (!a.passenger && !a.riders && this.pl) { const h = this.behind(a, 0, this.tmpEnd || (this.tmpEnd = {})); if (Math.hypot(h.x - this.pl.x, h.z - this.pl.z) > 150) { a.dead = true; a.why = 'rand net'; return; } }
        // eindstation: even wachten en terugrijden
        a.v = 0; a.wait = 20; a.reverseAfter = true; return;
      }
      // einde van een vaste buslijn (de laan houdt op aan een groot gebouw of park, js/megaplan.js lineRuns):
      // ver van de speler verdwijnt de bus (de rit blijft bewaard); dichtbij rijdt hij leeg en buiten dienst verder
      if (a.kind === 'bus' && a.line && a.line[0] === 'B' && !a.player && !a.passenger && !opts.some(o => o.e.line === a.line || (o.e.conn && o.e.next[1].some(n => n.e.line === a.line)))) {
        const h = this.behind(a, 0, this.tmpEnd || (this.tmpEnd = {}));
        if (!this.pl || Math.hypot(h.x - this.pl.x, h.z - this.pl.z) > 150) { a.d = r.dir > 0 ? e.len : 0; a.dead = true; a.why = 'einde lijn'; return; }
        if (a.trip) { this.trips.alight(a, a.trip.occ); a.trip.dest = 'Niet in dienst'; }
        a.oos = true; a.line = null;
      }
      // Grand Central: een wisselstraat in zonder vergrendeling mag niet: dan aan het einde van dit stuk spoor wachten
      if (!(a.gcPick && opts.includes(a.gcPick)) && !a.player && (a.kind === 'train' || a.kind === 'tram' || a.kind === 'metro') && opts.some(q => q.e.throat)) {
        a.gcPick = this.gcPickNext(a, opts) || null;
        if (!a.gcPick) { a.d = r.dir > 0 ? e.len : 0; a.v = 0; return; }
      }
      const o = a.gcPick && opts.includes(a.gcPick) ? a.gcPick : this.choose(a, opts);
      if (o === a.gcPick) a.gcPick = null;
      a.route.unshift({ e: o.e, dir: o.dir });
      a.d = o.dir > 0 ? over : o.e.len - over;
      dist = 0;
      // route niet langer dan nodig
      let tot = 0, i = 0;
      for (; i < a.route.length; i++) { tot += a.route[i].e.len; if (tot > a.L + 40) break; }
      a.route.length = Math.min(a.route.length, i + 2);
    }
  }

  makeWarn() {
    const m = new THREE.InstancedMesh(new THREE.BoxGeometry(0.06, 0.07, 0.22), new THREE.MeshBasicMaterial({ color: 0xffa020, toneMapped: false }), 600);
    m.count = 0; m.frustumCulled = false; this.group.add(m); this.warnMesh = m; return m;
  }
  // ── busremise (TERRANOVA 15, js/megacity.js BUS_DEPOT) ──
  // Rond de remise staan bussen op hun stallingsplaats (aan de laadpaal). Hoeveel er staan volgt de dienstregeling
  // van de periode: in de spits rijden bijna alle bussen (4 reserve), 's nachts staan er 17. Moet er een bus bij
  // (spits begint), dan rijdt er een van zijn plaats door de poort naar de dichtste rijstrook met een buslijn (B11 of B31) en gaat daar in dienst
  // (een echte lijnbus met rit, js/ovtrips.js). Moet er een bus af, dan rijdt een lijnbus die bij de poort is de remise
  // in (of, als de speler ver weg is, staat hij er al). Ver van de remise is er niets: geen kost.
  depotTick(dt, player, period) {
    const D = this.busDepot; if (!D) return;
    const st = this.depotStats || (this.depotStats = { uitgerukt: 0, ingerukt: 0, geparkeerd: 0, gewenst: 0, uitrijdend: 0 });
    const parked = this.agents.filter(a => a.parked && !a.dead);
    if (Math.hypot(D.cx - player.x, D.cz - player.z) > 480) { for (const a of parked) { a.dead = true; a.why = 'remise'; } this.depotInit = false; st.geparkeerd = 0; return; }
    const need = { spits: 1, dal: 2 / 3, avond: 0.5, nacht: 1 / 3 }[period] ?? 2 / 3;
    // stalling aan de laan (met poort): 2 reserve in de spits tot 10 's nachts; de andere stalling: vaste reserve- en
    // onderhoudsbussen (6, rijden niet uit)
    const want = 2 + Math.round(10 * (1 - need)), reserveWant = 6;
    const used = new Set(parked.map(a => a.bay)), G = (this.G ?? 0) - 1;
    const park = (i) => {
      const b = D.bays[i], P = b.exit || [[b.x, b.z1], [b.x, b.z0]];
      const pts = new Float32Array(P.flatMap(([x, z]) => [x, G, z])), e = makeEdge('remise:' + i, 'road', pts, false);
      let c = null; for (let k = 0; k < 6 && (!c || c.L > 12.5); k++) c = consist('bus', Math.random());
      if (c.L > 12.5) return null;
      const a = { kind: 'bus', ...c, route: [{ e, dir: 1 }], d: 13, v: 0, wait: 0, r: Math.random(), color: BUS_COLORS[i % BUS_COLORS.length], phase: 0, parked: true, bay: i };
      this.agents.push(a); used.add(i); return a;
    };
    const freeBay = (exitOnly) => D.bays.findIndex((b, i) => !used.has(i) && (!exitOnly || b.exit));
    // eerste keer in de buurt: de stand van de dienstregeling (eerst de reserveplaatsen, dan de stalling aan de laan)
    if (!this.depotInit) {
      this.depotInit = true;
      let n = parked.filter(a => D.bays[a.bay].exit).length, r = parked.length - n;
      D.bays.forEach((b, i) => { if (used.has(i)) return; if (b.exit && n < want && park(i)) n++; else if (!b.exit && r < reserveWant && park(i)) r++; });
    }
    // uitrijdende bussen: over het middenpad en door de poort; aan de rijstrook gaat een lijnbus in dienst
    for (const a of parked) if (a.leaving) {
      const e = a.route[0].e; a.v = 4.5; a.d = Math.min(e.len, a.d + 4.5 * dt);
      if (a.d >= e.len - 0.1) {
        const end = { x: e.pts[e.pts.length - 3], z: e.pts[e.pts.length - 1] };
        this.spawnNearPos = true; const nb = this.spawn('bus', end, false); this.spawnNearPos = false;
        if (nb) { nb.fromDepot = true; nb.color = a.color; a.dead = true; a.why = 'remise uit'; st.uitgerukt++; (st.uit || (st.uit = [])).push({ lijn: nb.line || null, rit: nb.trip ? nb.trip.id : null }); if (st.uit.length > 20) st.uit.shift(); }
      }
    }
    st.geparkeerd = parked.filter(a => !a.leaving && D.bays[a.bay].exit).length; st.reserve = parked.filter(a => !D.bays[a.bay].exit).length; st.uitrijdend = parked.filter(a => a.leaving).length; st.gewenst = want;
    this.depotT = (this.depotT || 0) + dt; if (this.depotT < 12) return; this.depotT = 0;
    const atBay = parked.filter(a => !a.leaving && D.bays[a.bay].exit);
    if (atBay.length > want) {
      const a = atBay.find(x => D.bays[x.bay].exit); if (a) { a.leaving = true; }
    } else if (atBay.length < want) {
      const i = freeBay(true); if (i < 0) return;
      const gate = (D.bays.find(b => b.exit) || {}).exit?.[4];
      const tmp = this.tmpDep || (this.tmpDep = {});
      const b = gate && this.agents.find(x => x.kind === 'bus' && !x.parked && !x.dead && !x.player && !x.passenger && !x.riders && !x.npc && (() => { const h = this.behind(x, 0, tmp); return Math.hypot(h.x - gate[0], h.z - gate[1]) < 150; })());
      if (b) { b.dead = true; b.why = 'remise in'; if (park(i)) st.ingerukt++; }
      else if (Math.hypot(D.cx - player.x, D.cz - player.z) > 250) { if (park(i)) st.ingerukt++; } // binnengekomen terwijl niemand keek
    }
  }
  // bestemmingsdisplay aan de voorkant (metro, tram, bus) met echte tekst: lijn en eindhalte van de rit.
  // Alleen voor voertuigen binnen 140 m (hooguit 16 tegelijk); één textuur per tekst, hergebruikt.
  headSign(a, s, yaw, x, y, z, player) {
    if (!(a.kind === 'metro' || a.kind === 'tram' || a.kind === 'bus') || Math.hypot(x - player.x, z - player.z) > 140) return;
    const dest = a.trip && a.trip.dest; if (!dest) return;
    const text = `${a.line ? a.line + '  ' : ''}${dest.replace(/^Metro /, '')}`;
    if (!this.signs) { this.signs = []; this.signTex = new Map(); this.signGeo = new THREE.PlaneGeometry(1, 1); }
    if (this.signUsed >= 16) return;
    let tex = this.signTex.get(text);
    if (!tex) {
      if (this.signTex.size > 64) { for (const t of this.signTex.values()) t.dispose(); this.signTex.clear(); }
      const c = document.createElement('canvas'); c.width = 512; c.height = 96; const g = c.getContext('2d');
      g.fillStyle = '#0a0d10'; g.fillRect(0, 0, 512, 96); g.fillStyle = '#ffb627'; g.font = 'bold 58px system-ui, sans-serif'; g.textBaseline = 'middle';
      let fs = 58; while (g.measureText(text).width > 490 && fs > 26) { fs -= 4; g.font = `bold ${fs}px system-ui, sans-serif`; }
      g.fillText(text, 256 - g.measureText(text).width / 2, 50);
      tex = new THREE.CanvasTexture(c); tex.colorSpace = THREE.SRGBColorSpace; this.signTex.set(text, tex);
    }
    let m = this.signs[this.signUsed];
    if (!m) { m = new THREE.Mesh(this.signGeo, new THREE.MeshBasicMaterial({ map: tex, toneMapped: false })); this.group.add(m); this.signs.push(m); }
    if (m.material.map !== tex) { m.material.map = tex; m.material.needsUpdate = true; }
    this.signUsed++;
    const box = this.models[s.m] && this.models[s.m].paint && (this.models[s.m].paint.boundingBox || (this.models[s.m].paint.computeBoundingBox(), this.models[s.m].paint.boundingBox));
    const top = box ? box.max.y : 3, front = box ? box.max.z : s.len / 2, w = a.kind === 'bus' ? 1.7 : 1.5;
    const fx = Math.sin(yaw), fz = Math.cos(yaw), ahead = front + 0.03;
    // (x, y, z) = midden van het eerste deel; het display hangt net voor de voorkant, bovenaan
    m.position.set(x + fx * ahead, y + top - 0.42, z + fz * ahead); m.rotation.set(0, yaw, 0); m.scale.set(w, w * 0.19, 1); m.visible = true;
  }
  // vaste onderdelen (trim) van één voertuigdeel: volledig of (ver weg) zonder interieur; matrix in this.m4
  putTrim(M, far, cov) {
    const lo = M.set.trimLo, hi = M.set.trim;
    if (!lo) { if (hi) { hi.setMatrixAt(M.n - 1, this.m4); hi.setColorAt(M.n - 1, cov); } return; }
    if (far) { const j = M.nLo++; lo.setMatrixAt(j, this.m4); lo.setColorAt(j, cov); this.lodStat.licht++; }
    else { const j = M.nHi++; hi.setMatrixAt(j, this.m4); hi.setColorAt(j, cov); this.lodStat.vol++; }
  }
  // licht op een voertuig onder een dak (tunnel, metro, overkapt station): dezelfde lampverlichting als de wanden
  // in de wereldshader (warm, ±0,62), in plaats van zon of nacht. Elke 0,5 s per voertuig opnieuw bepaald
  // (kijkt in de echte blokken boven het dak). Geeft een kleurfactor terug t.o.v. het buitenlicht.
  coverLight(a, h, light) {
    if (!this.cov) { this.cov = new THREE.Color(); this.white = new THREE.Color(1, 1, 1); }
    if (!this.solidAt) return this.white;
    if (a.covT === undefined || this.clock - a.covT > 0.5) {
      a.covT = this.clock; const y0 = Math.floor(h.y) + 5; let c = false;
      for (let y = y0; y < y0 + 28 && !c; y += 2) if (this.solidAt(Math.floor(h.x), y, Math.floor(h.z))) c = true;
      a.covered = c;
    }
    if (!a.covered) return this.white;
    const k = 0.62 / Math.max(0.05, light);
    return this.cov.setRGB(k, k * 0.9, k * 0.76);
  }

  update(dt, player, day, hour = 12) {
    if (!this.tiles) return;
    this.hour = hour; const period = this.period = periodOfHour(hour); this.pl = player;
    this.clock += dt; this.dt = dt;
    const now = this.clock;
    if (this.dirty && now - this.lastBuild > 1.5) { this.dirty = false; this.lastBuild = now; this.realBuild(); }
    const light = 0.18 + 0.82 * day;
    this.mats.paint.color.setScalar(light); this.mats.trim.color.setScalar(light); this.mats.rail.color.setScalar(light);
    // ramen: overdag donker glas, 's avonds de binnenverlichting
    // overdag licht getint en doorzichtig, 's avonds warm verlicht (binnenverlichting), iets minder doorzichtig
    { const n = Math.max(0, Math.min(1, (0.55 - day) / 0.35)); this.mats.win.color.setRGB(0.35 + 0.63 * n, 0.42 + 0.52 * n, 0.5 + 0.3 * n); this.mats.win.opacity = 0.28 + 0.32 * n; }
    this.mats.light.color.setScalar(day > 0.6 ? 0.75 : 1.15);
    // hoeveel van elk
    const L = this.net.len;
    const want = {
      car: Math.min(260, Math.floor(L.road / 40)),
      bus: L.road > 400 ? Math.min(14, Math.max(1, Math.floor((L.major > 300 ? L.major : L.road / 3) / 380))) : 0,
      tram: L.tram > 250 ? Math.min(10, Math.max(1, Math.floor(L.tram / 650))) : 0,
      train: L.rail > 500 && !this.noTrains ? Math.min(6, Math.max(1, Math.floor(L.rail / 1800))) : 0, // Alpenwereld: treinen volgens de dienstregeling (rail.js)
      walk: Math.min(this.PMAX, Math.floor(L.walk / (L.road > 0 ? 20 : 70))), // op een bergpad minder druk
      metro: L.metro > 200 ? Math.min(8, Math.max(1, Math.floor(L.metro / 600))) : 0,
      ship: Math.min(9, Math.floor(L.water / 450) + Math.floor(L.sea / 1400) + (L.water + L.sea > 200 ? 1 : 0)),
    };
    // dienstregeling: minder voertuigen buiten de spits
    this.full = { ...want };
    for (const k of ['car', 'bus', 'tram', 'metro', 'train']) want[k] = scaled(want[k], k, period);
    const have = { car: 0, bus: 0, tram: 0, train: 0, walk: 0, ship: 0, metro: 0 };
    for (const a of this.agents) {
      if (a.parked) continue; // in de busremise (depotTick)
      const h = this.behind(a, 0, this.tmpA), d = Math.hypot(h.x - player.x, h.z - player.z);
      if (d > RANGE + 120 && !a.player && !a.passenger && !a.riders) { a.dead = true; a.why = 'ver'; }
      // te veel voor deze periode: buiten zicht uit dienst nemen, of aan de volgende halte (eindrit)
      else if (have[a.kind] >= want[a.kind] && want[a.kind] !== undefined && !a.player && !a.passenger && !a.riders && !a.npc && a.kind !== 'walk' && a.kind !== 'ship' && (d > 220 || (a.wait > 0 && a.atStop))) { a.dead = true; a.retired = true; a.why = 'uit dienst'; }
      else have[a.kind]++;
    }
    this.have = have; this.want = want;
    for (const k of Object.keys(want)) {
      let tries = 0;
      // OV: in dienst komen volgens het interval van de periode (bij het laden van de wereld meteen)
      const hw = HEADWAY[period][k], last = (this.lastSpawn || (this.lastSpawn = {}))[k];
      const gated = hw && have[k] >= Math.ceil(want[k] / 2);
      if (gated && last !== undefined && now - last < hw) continue;
      while (have[k] < want[k] && tries++ < (this.agents.length ? 6 : 400)) if (this.spawn(k, player, this.agents.length > 20 && k !== 'train' && k !== 'tram')) { have[k]++; if (hw) this.lastSpawn[k] = now; if (gated) break; }
    }
    this.depotTick(dt, player, period);
    // afstand houden: wie staat er voor me op dezelfde rand?
    const onEdge = new Map();
    for (const a of this.agents) {
      if (a.dead || a.kind === 'walk') continue;
      const id = a.route[0].e.id; let l = onEdge.get(id); if (!l) onEdge.set(id, l = []); l.push(a);
    }
    for (const a of this.agents) {
      if (a.dead) continue;
      if (a.parked) { this.place(a); continue; } // geparkeerd of uitrijdend in de remise: depotTick beweegt hem
      const r = a.route[0], e = r.e;
      if (a.wait > 0) {
        a.wait -= dt;
        if (a.wait <= 0 && a.reverseAfter) { a.reverseAfter = false; this.reverse(a); }
        this.place(a); continue;
      }
      let target = a.kind === 'walk' ? SPEED.walk * (0.85 + a.r * 0.3) : a.kind === 'ship' ? a.vmax : SPEED[a.kind] * (0.85 + a.r * 0.3);
      if (a.kind !== 'walk' && a.kind !== 'ship' && this.weatherSpeed) target *= this.weatherSpeed; // voorzichtiger bij regen, sneeuw, mist (js/weather.js)
      if (a.emergency) target *= 1.35;
      if (e.conn) target = Math.min(target, 6.5);
      // verkeerslicht: rood of oranje = stoppen voor de streep
      if (e.sig && !a.emergency && r.dir > 0) for (const sg of e.sig) {
        const dist = sg.d - a.d; if (dist < -1 || dist > 45) continue;
        const ph = ((this.clock + sg.sg.off) % 44), green = sg.axis === 0 ? ph < 19 : (ph >= 22 && ph < 41);
        const amber = sg.axis === 0 ? (ph >= 19 && ph < 22) : ph >= 41;
        if (!green && !(amber && dist < 10)) target = Math.min(target, Math.max(0, Math.sqrt(Math.max(0, 2 * 3 * (dist - 1)))));
      }
      // overweg dicht (er komt een trein): wachten voor de slagboom
      if (this.stopZones && this.stopZones.length && a.kind !== 'walk' && a.kind !== 'train' && a.kind !== 'ship' && a.kind !== 'metro') {
        at(e, a.d, this._p0 || (this._p0 = {})); at(e, a.d + r.dir * 6, this._p1 || (this._p1 = {}));
        for (const z of this.stopZones) {
          const d0 = Math.hypot(this._p0.x - z.x, this._p0.z - z.z); if (d0 < z.r || d0 > z.r + 40) continue;
          if (Math.hypot(this._p1.x - z.x, this._p1.z - z.z) < d0) target = Math.min(target, Math.max(0, (d0 - z.r - 1) * 0.8));
        }
      }
      // voorrang: kruisend verkeer van rechts of op de grote weg eerst
      if (e.yields && a.kind !== 'walk' && r.dir > 0) {
        for (const y of e.yields) {
          const dist = y.d - a.d; if (dist < 0 || dist > 22) continue;
          const l2 = onEdge.get(y.o.id); if (!l2) continue;
          let busy = false;
          for (const b of l2) { const gap = y.od - b.d; if (b !== a && gap > -4 && gap < 28 && (b.v > 1 || gap > -4 && gap < 6)) { busy = true; break; } }
          a.yieldT = busy ? (a.yieldT || 0) + dt : 0;
          if (busy && a.yieldT < 8) target = Math.min(target, Math.max(0, (dist - 4) * 0.8));
        }
      }
      if (a.kind !== 'walk') {
        // voorligger
        const ahead = (b) => (b.d - a.d) * r.dir;
        let gap = 1e9;
        const l = onEdge.get(e.id);
        if (l) for (const b of l) if (b !== a && b.route[0].dir === r.dir) { const g = ahead(b); if (g > 0 && g - b.L < gap) gap = g - b.L; }
        const left = r.dir > 0 ? e.len - a.d : a.d;
        if (left < 30) for (const n of e.next[r.dir > 0 ? 1 : 0]) {
          const l2 = onEdge.get(n.e.id); if (!l2) continue;
          for (const b of l2) { const g = left + (n.dir > 0 ? b.d : n.e.len - b.d) - b.L; if (b !== a && g < gap) gap = g; }
        }
        a.gapAhead = gap;
        if (gap < 1e8) target = Math.min(target, Math.max(0, (gap - 3) * 0.9));
        // Grand Central: vóór een wisselstraat een vrij perronspoor en de wisselstraat zelf vastleggen, anders wachten
        if ((a.kind === 'train' || a.kind === 'tram' || a.kind === 'metro') && !a.player && left < 120) {
          const nx = e.next[r.dir > 0 ? 1 : 0];
          if (nx.length && nx.some(n => n.e.throat)) {
            if (!a.gcPick || !nx.includes(a.gcPick)) a.gcPick = this.gcPickNext(a, nx) || null;
            if (!a.gcPick) { target = Math.min(target, Math.max(0, Math.sqrt(2 * 0.8 * Math.max(0, left - 10)))); a.gcWait = (a.gcWait || 0) + dt; } else a.gcWait = 0;
          }
        }
        // haltes
        if ((a.kind === 'bus' || a.kind === 'tram' || a.kind === 'train' || a.kind === 'metro') && e.stops.length && !a.oos) {
          const half = a.kind === 'bus' ? 0 : a.L / 2;
          for (const sd of e.stops) {
            const key = e.id + '@' + sd;
            if (a.lastStop === key) continue;
            const goal = Math.max(0.5, Math.min(e.len - 0.5, sd + half * r.dir));
            const dist = (goal - a.d) * r.dir;
            if (dist < -1 || dist > 120) continue;
            if (dist < 0.6) {
              this.measureDelay(a);
              if (this.onArrive) { try { this.onArrive(a, this.behind(a, a.L / 2, {})); } catch { /* geluid mag het verkeer nooit stoppen */ } }
              a.v = 0; a.wait = a.dwell = (DWELL[this.period || 'dal'][a.kind] ?? 12); a.platN = this.platformSide(a); a.lastStop = key; a.atStop = (e.stopNames && e.stopNames[e.stops.indexOf(sd)]) || 'Station'; target = 0;
              // haltes die echt bediend worden (voor de reizigers die vanzelf verschijnen, js/travelers.js): plek van het voertuig aan de halte
              a.stopSeq = (a.stopSeq || 0) + 1; { const hm = this.behind(a, a.L / 2, {}); (this.served || (this.served = new Map())).set(key + '|' + a.kind, { name: a.atStop, kind: a.kind, x: hm.x, y: hm.y, z: hm.z, t: this.clock || 0 }); }
              // reizigers: bij bussen vlakbij doen de zichtbare wachtenden het (js/buspax.js), anders de ritlaag
              if (a.trip) { const hh = this.behind(a, 0, this.tmpB2 || (this.tmpB2 = {})); if (a.kind !== 'bus' || Math.hypot(hh.x - player.x, hh.z - player.z) > 225) this.trips.stopLight(a, this.period || 'dal', a.trip.dest && a.atStop === a.trip.dest); a.trip.nextStop = null; }
              break;
            }
            target = Math.min(target, Math.sqrt(2 * 1.1 * dist) + 0.3);
          }
        }
      }
      if (a.player) {
        // bestuurd door de speler: tractie en rem (en noodstop vlak achter een ander voertuig)
        const c = a.player, vmax = a.kind === 'train' ? 44 : a.kind === 'ship' ? a.vmax * 1.6 : a.kind === 'metro' ? 25 : 19;
        // treinbeveiliging (js/atb.js via js/drive.js): ATB en waakremming = volle rem zonder tractie, STS = noodremming
        const forced = c.atb === 'nood' ? 2 : c.atb ? 1 : 0, thr = forced ? 0 : c.throttle, brk = forced ? 1 : c.brake;
        const acc = (a.kind === 'train' ? 1.0 : 1.3) * thr - (a.kind === 'train' ? 1.2 : 1.6) * brk - 0.004 * a.v - (c.emergency || forced === 2 ? 2.5 : 0);
        a.v = Math.max(0, Math.min(vmax, a.v + acc * dt));
        if (c.doors || a.endOfLine && c.throttle === 0) a.v = 0;
        if ((a.gapAhead ?? 1e9) < 4) a.v = 0; // niet op een ander voertuig botsen
        a.nextStop = this.nextStop(a);
        if (a.v > 0) { a.endOfLine = false; this.move(a, a.v * dt); }
        continue;
      }
      const acc = a.kind === 'train' ? 0.8 : a.kind === 'walk' ? 3 : 2.5;
      a.v += Math.max(-6 * dt, Math.min(acc * dt, target - a.v));
      if (a.v > 0) this.move(a, a.v * dt);
      if (!a.dead) this.place(a);
    }
    this.sweepDead();
    this.flush(player, day);
  }

  // volgende halte vóór de neus (op deze rand en de volgende)
  nextStop(a) {
    const r = a.route[0], e = r.e;
    let best = null;
    const look = (edge, dir, base, from) => {
      edge.stops.forEach((sd, i) => {
        const dist = base + (dir > 0 ? sd - from : from - sd);
        if (dist > -a.L && (!best || dist < best.dist)) best = { dist, name: (edge.stopNames && edge.stopNames[i]) || 'Station', key: edge.id + '@' + sd };
      });
    };
    look(e, r.dir, 0, a.d);
    const left = r.dir > 0 ? e.len - a.d : a.d;
    for (const n of e.next[r.dir > 0 ? 1 : 0]) look(n.e, n.dir, left, n.dir > 0 ? 0 : n.e.len);
    return best;
  }
  // volgende halte verder vooruit (tot ± 4 km): langs de meest rechte voortzetting van de route, zoals terminus()
  nextStopFar(a, maxD = 4000) {
    let r = a.route[0], e = r.e, dir = r.dir, d = a.d, base = 0, guard = 0;
    while (e && guard++ < 80 && base < maxD) {
      let best = null;
      (e.stops || []).forEach((sd, i) => { const ds = dir > 0 ? sd - d : d - sd; if (ds > (guard === 1 ? -a.L * 0.5 : -1) && (!best || ds < best.ds)) best = { ds, name: (e.stopNames && e.stopNames[i]) || 'Station' }; });
      if (best) return { dist: base + best.ds, name: best.name };
      base += dir > 0 ? e.len - d : d;
      const opts = e.next[dir > 0 ? 1 : 0]; if (!opts.length) break;
      const out = dir > 0 ? e.t1 : [-e.t0[0], -e.t0[1]];
      let nb = opts[0], bs = -2;
      for (const o of opts) { const inn = o.dir > 0 ? o.e.t0 : [-o.e.t1[0], -o.e.t1[1]], sc = out[0] * inn[0] + out[1] * inn[1]; if (sc > bs) { bs = sc; nb = o; } }
      e = nb.e; dir = nb.dir; d = dir > 0 ? 0 : e.len;
    }
    return null;
  }
  // eindbestemming: laatste halte als je rechtdoor blijft rijden (voor het bestemmingsscherm)
  terminus(a) {
    let r = a.route[0], e = r.e, dir = r.dir, name = null, guard = 0, d = a.d;
    while (e && guard++ < 60) {
      const list = (e.stops || []).map((sd, i) => [sd, e.stopNames ? e.stopNames[i] : null]).filter(([sd]) => (dir > 0 ? sd > d : sd < d));
      list.sort((x, y) => dir > 0 ? x[0] - y[0] : y[0] - x[0]);
      if (list.length) name = list[list.length - 1][1] || name;
      const opts = e.next[dir > 0 ? 1 : 0]; if (!opts.length) break;
      const out = dir > 0 ? e.t1 : [-e.t0[0], -e.t0[1]];
      let best = opts[0], bs = -2;
      for (const o of opts) { const inn = o.dir > 0 ? o.e.t0 : [-o.e.t1[0], -o.e.t1[1]], sc = out[0] * inn[0] + out[1] * inn[1]; if (sc > bs) { bs = sc; best = o; } }
      e = best.e; dir = best.dir; d = dir > 0 ? -1 : 1e9;
    }
    return name;
  }
  // in de buurt van de speler: dichtstbijzijnde voertuig (om in te stappen)
  nearestVehicle(p, maxD = 7) {
    let best = null, bd = maxD;
    for (const a of this.agents) {
      if (a.kind === 'walk' || a.kind === 'ship' || a.dead) continue;
      for (let s = 0; s <= a.L; s += 4) {
        const q = this.behind(a, s, this.tmpA), d = Math.hypot(q.x - p.x, q.z - p.z);
        if (d < bd && Math.abs(q.y - p.y) < 5) { bd = d; best = a; }
      }
    }
    for (const c of this.parked) { const d = Math.hypot(c.x - p.x, c.z - p.z); if (d < bd) { bd = d; best = c; } }
    return best;
  }
  // vaste figuren bij haltes en (via extraNpcs) aan de gates
  npcList() {
    if (this.npcCache && this.npcStops === this.net.stops && this.npcExtra === this.extraNpcs) return this.npcCache;
    const out = [], rnd = (k) => { const v = Math.sin(k * 12.9898) * 43758.5453; return v - Math.floor(v); };
    const person = (x, y, z, yaw, k, uniform) => out.push({ x, y, z, yaw, size: 0.92 + rnd(k + 5) * 0.16,
      shirt: uniform ? uniform[0] : SHIRTS[Math.floor(rnd(k) * SHIRTS.length)], pants: uniform ? uniform[1] : PANTS[Math.floor(rnd(k + 1) * PANTS.length)],
      skin: SKIN[Math.floor(rnd(k + 2) * SKIN.length)], hair: HAIR[Math.floor(rnd(k + 3) * HAIR.length)], wave: uniform && rnd(k + 9) < 0.15 });
    let k = 1;
    for (const st of this.net.stops || []) {
      const base = st.x * 0.37 + st.z * 0.71;
      const y = st.kind === 'metrostop' ? st.y + 1 : st.y + 1;
      if (st.kind !== 'busstop') person(st.x + 1.5, y, st.z + 0.5, 0.3, base + k++, [0x1c2c5a, 0x1a1d24]); // personeel
      const n = st.kind === 'busstop' ? 2 : 4;
      for (let i = 0; i < n; i++) person(st.x + (rnd(base + i) - 0.5) * 6, y, st.z + (rnd(base + i + 9) - 0.5) * 3, rnd(base + i + 3) * 6.28, base + 10 + i);
    }
    for (const e of this.extraNpcs || []) person(e.x, e.y, e.z, e.yaw || 0, e.x + e.z, e.uniform);
    this.npcCache = out; this.npcStops = this.net.stops; this.npcExtra = this.extraNpcs;
    return out;
  }
  // matrices klaarzetten (alleen wat dichtbij is)
  place(a) { a.vis = true; }
  flush(player, day = 1) {
    const light = 0.18 + 0.82 * day;
    for (const m of Object.values(this.meshes)) { m.n = 0; m.nHi = 0; m.nLo = 0; }
    if (this.warnMesh) this.warnMesh.count = 0;
    this.signUsed = 0;
    this.lodStat = { vol: 0, licht: 0, blok: 0 };
    // TERRANOVA 17.0: derde LOD-niveau voor ver weg: één eenvoudige gekleurde vorm per wagon of carrosserie
    if (!this.boxMesh) { const bm = new THREE.InstancedMesh(new THREE.BoxGeometry(1, 1, 1).translate(0, 0.5, 0), new THREE.MeshBasicMaterial({ color: 0xffffff }), 2500); bm.count = 0; bm.frustumCulled = false; this.group.add(bm); this.boxMesh = bm; }
    this.boxN = 0;
    if (!this.carLights) { const L = new THREE.InstancedMesh(new THREE.BoxGeometry(0.22, 0.12, 0.06), new THREE.MeshBasicMaterial({ color: 0xffffff, toneMapped: false }), 400); L.count = 0; L.frustumCulled = false; this.group.add(L); this.carLights = L; }
    this.carLights.count = 0;
    if (!this.suitcases) { const S = new THREE.InstancedMesh(new THREE.BoxGeometry(0.38, 0.55, 0.22), new THREE.MeshBasicMaterial({ color: 0xffffff }), 200); S.count = 0; S.frustumCulled = false; this.group.add(S); this.suitcases = S; }
    this.suitN = 0;
    // koplampbundels op het wegdek ('s nachts, TERRANOVA 15): één doorzichtig vlak per voertuig, additief, één tekenopdracht
    if (!this.beams) {
      const g = new THREE.PlaneGeometry(3.4, 10); g.rotateX(-Math.PI / 2); g.translate(0, 0, 5.2);
      const m = new THREE.MeshBasicMaterial({ color: 0xffe2a0, transparent: true, opacity: 0.32, blending: THREE.AdditiveBlending, depthWrite: false });
      this.beams = new THREE.InstancedMesh(g, m, 96); this.beams.frustumCulled = false; this.beams.renderOrder = 2; this.group.add(this.beams);
    }
    this.beams.count = 0; this.beamOn = day < 0.35; this.beams.material.opacity = 0.32 * Math.min(1, (0.35 - day) / 0.15);
    let pn = 0;
    const P = this.people, A = this.tmpA, Bp = this.tmpB;
    // NPC's die op een vaste plek staan: personeel, wachtende reizigers, piloten, grondpersoneel
    const npcs = this.npcList();
    for (const n of npcs) {
      if (pn >= this.PMAX - 40) break;
      if (Math.hypot(n.x - player.x, n.z - player.z) > 160) continue;
      const sc = n.size, hip = n.y + 0.92 * sc + Math.sin(this.clock * 1.6 + n.z) * 0.008, yaw = n.yaw, br = Math.sin(this.clock * 1.3 + n.x) * 0.04;
      const look = Math.sin(this.clock * 0.25 + n.x * 0.7) > 0.7 ? 0.6 * Math.sin(this.clock * 0.8 + n.z) : 0; // 17.0: wachtenden kijken af en toe rond
      const put = (m, i, ox, oy, rot, color, yawOff = 0) => {
        this.e.set(rot, yaw + yawOff, 0); this.q.setFromEuler(this.e);
        this.v.set(n.x + Math.cos(yaw) * ox, oy, n.z - Math.sin(yaw) * ox); this.s.setScalar(sc);
        m.setMatrixAt(i, this.m4.compose(this.v, this.q, this.s));
        if (color != null && m.instanceColor) m.setColorAt(i, this.c.setHex(color));
      };
      put(P.leg, pn * 2, 0.11 * sc, hip, 0, n.pants); put(P.leg, pn * 2 + 1, -0.11 * sc, hip, 0, n.pants);
      put(P.shoe, pn * 2, 0.11 * sc, hip, 0); put(P.shoe, pn * 2 + 1, -0.11 * sc, hip, 0);
      put(P.torso, pn, 0, hip, 0, n.shirt);
      put(P.arm, pn * 2, 0.29 * sc, hip + 0.58 * sc, br + (n.wave ? -2.6 : 0), n.shirt); put(P.arm, pn * 2 + 1, -0.29 * sc, hip + 0.58 * sc, -br, n.shirt);
      put(P.head, pn, 0, hip + 0.63 * sc, 0, n.skin, look); put(P.hair, pn, 0, hip + 0.63 * sc, 0, n.hair, look);
      pn++;
    }
    for (const a of this.agents) {
      if (a.kind === 'walk') {
        if (pn >= this.PMAX) continue;
        this.behind(a, 0, A);
        const dx = A.x - player.x, dz = A.z - player.z;
        if (dx * dx + dz * dz > 220 * 220) continue;
        const l = Math.hypot(A.tx, A.tz) || 1, dir = a.route[0].dir;
        const fx = A.tx / l * dir, fz = A.tz / l * dir;
        const x = A.x - fz * a.side, z = A.z + fx * a.side, yaw = Math.atan2(fx, fz), sc = a.size;
        a.phase += (a.v || 0) * (this.dt || 0.016) * 2.6;
        const sw = Math.sin(a.phase * 2) * 0.55 * Math.min(1, (a.v || 0) / 1.2);
        // 17.0: op en neer bij elke stap, af en toe omkijken, een deel trekt een rolkoffer (reizigers)
        const hip = A.y + 0.92 * sc + Math.abs(Math.sin(a.phase * 2)) * 0.035 * Math.min(1, (a.v || 0) / 1.2);
        if (a.koffer === undefined) a.koffer = (a.size * 1000 % 1) < 0.22;
        const look = Math.sin(this.clock * 0.35 + a.phase * 0.1 + a.size * 40) > 0.8 ? 0.55 * Math.sin(this.clock * 1.1 + a.size * 9) : 0;
        const put = (m, i, ox, oy, rot, color, yawOff = 0) => {
          this.e.set(rot, yaw + yawOff, 0); this.q.setFromEuler(this.e);
          this.v.set(x + Math.cos(yaw) * ox, oy, z - Math.sin(yaw) * ox); this.s.setScalar(sc);
          m.setMatrixAt(i, this.m4.compose(this.v, this.q, this.s));
          if (color != null && m.instanceColor) m.setColorAt(i, this.c.setHex(color));
        };
        put(P.leg, pn * 2, 0.11 * sc, hip, sw, a.pants); put(P.leg, pn * 2 + 1, -0.11 * sc, hip, -sw, a.pants);
        put(P.shoe, pn * 2, 0.11 * sc, hip, sw); put(P.shoe, pn * 2 + 1, -0.11 * sc, hip, -sw);
        put(P.torso, pn, 0, hip, 0, a.shirt);
        put(P.arm, pn * 2, 0.29 * sc, hip + 0.58 * sc, -sw * 0.8, a.shirt); put(P.arm, pn * 2 + 1, -0.29 * sc, hip + 0.58 * sc, a.koffer ? 0.55 : sw * 0.8, a.shirt);
        put(P.head, pn, 0, hip + 0.63 * sc, 0, a.skin, look); put(P.hair, pn, 0, hip + 0.63 * sc, 0, a.hair, look);
        if (a.koffer && this.suitcases && this.suitN < 200) { // rolkoffer schuin achter de rechterhand
          const j = this.suitN++; this.e.set(0.35, yaw, 0); this.q.setFromEuler(this.e);
          this.v.set(x - Math.cos(yaw) * 0.32 * sc - fx * 0.45, A.y + 0.32, z + Math.sin(yaw) * 0.32 * sc - fz * 0.45); this.s.setScalar(sc);
          this.suitcases.setMatrixAt(j, this.m4.compose(this.v, this.q, this.s)); this.suitcases.setColorAt(j, this.c.setHex([0x1d2b3a, 0x7a1f2b, 0x2f3b2c, 0x444a52][Math.floor(a.size * 37) % 4]));
        }
        pn++;
        continue;
      }
      const h = this.behind(a, 0, A);
      if (Math.hypot(h.x - player.x, h.z - player.z) > RANGE + a.L) continue;
      const cov = this.coverLight(a, h, light);
      // voertuig-LOD: vanaf ±70 m de versie zonder interieur (met marge, zodat hij niet heen en weer springt);
      // het voertuig waarin of waarmee de speler rijdt altijd volledig
      { const d = Math.hypot(h.x - player.x, h.z - player.z); a.lodFar = !a.player && !a.rider && (a.lodFar ? d > 62 : d > 72); a.lodBox = a.lodFar && BOX_DIM[a.kind] && (a.lodBox ? d > 210 : d > 230); }
      const lift = a.kind === 'train' || a.kind === 'metro' ? 0.2 : a.kind === 'tram' ? 0.05 : 0;
      if (a.emergency === undefined) a.emergency = a.secs && a.secs[0] && ['police', 'ambulance', 'fire'].includes(a.secs[0].m) ? a.secs[0].m : null;
      // deuren open bij een halte (AI) of als de bestuurder ze opent
      // deuren: alleen open als het voertuig stilstaat (nooit tijdens het rijden); doorF schuift rustig open en dicht
      const doorsOpen = (a.kind === 'metro' || a.kind === 'bus' || a.kind === 'tram') && (a.v || 0) < 0.1 && (a.player ? a.player.doors : (a.atStop !== false && a.wait > 2.5 && a.wait < (a.dwell || 18) - 1.5));
      a.doorsOpen = doorsOpen; a.doorF = Math.max(0, Math.min(1, (a.doorF || 0) + (doorsOpen ? 1 : -1) * (this.dt || 0.016) / 1.4));
      for (const s of a.secs) {
        const M = this.meshes[s.m];
        if (a.lodBox && this.boxN < 2500) { // ver weg: alleen een vorm met de afmetingen en kleur van het voertuig
          const f = this.behind(a, s.off - s.len / 2 + 0.3, A), b = this.behind(a, s.off + s.len / 2 - 0.3, Bp), [w, hh] = BOX_DIM[a.kind];
          this.e.set(-Math.atan2(f.y - b.y, Math.hypot(f.x - b.x, f.z - b.z) || 1), Math.atan2(f.x - b.x, f.z - b.z), 0); this.q.setFromEuler(this.e);
          this.v.set((f.x + b.x) / 2, (f.y + b.y) / 2 + lift, (f.z + b.z) / 2); this.s.set(w, hh, s.len - 0.4);
          const j = this.boxN++; this.boxMesh.setMatrixAt(j, this.m4.compose(this.v, this.q, this.s)); this.boxMesh.setColorAt(j, this.c.setHex(a.color || 0xdddddd).multiply(cov)); this.lodStat.blok++;
          continue;
        }
        if (M.n >= M.max) continue;
        const bog = Math.max(0.5, s.len / 2 - 2);
        const f = this.behind(a, s.off - bog, A), fx = f.x, fy = f.y, fz = f.z;
        const b = this.behind(a, s.off + bog, Bp);
        const dx = fx - b.x, dz = fz - b.z, hd = Math.hypot(dx, dz) || 1;
        let yaw = Math.atan2(dx, dz);
        if (s.flip) yaw += Math.PI;
        const pitch = Math.atan2(fy - b.y, hd) * (s.flip ? -1 : 1);
        this.e.set(-pitch, yaw, 0); this.q.setFromEuler(this.e);
        this.v.set((fx + b.x) / 2, (fy + b.y) / 2 + lift, (fz + b.z) / 2); this.s.set(1, 1, 1);
        this.m4.compose(this.v, this.q, this.s);
        const i = M.n++;
        for (const [kind, m] of Object.entries(M.set)) {
          if (kind === 'trim' || kind === 'trimLo') continue;
          m.setMatrixAt(i, this.m4);
          if (kind === 'paint') m.setColorAt(i, this.c.setHex(a.color).multiply(cov));
        }
        this.putTrim(M, a.lodFar, cov);
        if (s.beacon) { const side = Math.floor(this.clock * 5) % 2 ? 'L' : 'R', Bm = this.meshes['beacon' + s.beacon + side]; if (Bm && Bm.n < Bm.max) { const j = Bm.n++; for (const m of Object.values(Bm.set)) m.setMatrixAt(j, this.m4); } }
        if (s === a.secs[0] && !s.flip) this.headSign(a, s, yaw, this.v.x, this.v.y, this.v.z, player);
        // 17.0: remlichten (vertragen of stilstaan) en richtingaanwijzers (vlak voor een bocht op een kruispunt) bij auto's en bussen dichtbij
        if (s === a.secs[0] && (a.kind === 'car' || a.kind === 'bus') && this.carLights && Math.hypot(fx - player.x, fz - player.z) < 120) {
          const brake = (a.vPrevL !== undefined && a.v < a.vPrevL - 0.05) || a.v < 0.3; a.vPrevL = a.v;
          const c1 = a.route[1] && a.route[1].e, turn = c1 && c1.conn ? (c1.t0[0] * c1.t1[1] - c1.t0[1] * c1.t1[0]) : 0;
          const r0 = a.route[0], left = r0 ? (r0.dir > 0 ? r0.e.len - a.d : a.d) : 99, blink = Math.abs(turn) > 0.3 && left < 30 && Math.floor(this.clock * 3) % 2 === 0;
          const rear = this.behind(a, a.L - 0.15, this.tmpRear || (this.tmpRear = {})), fr = this.behind(a, 0.15, this.tmpFront || (this.tmpFront = {}));
          const yy = Math.atan2(fr.x - rear.x, fr.z - rear.z), cx = Math.cos(yy), sx = Math.sin(yy), half = a.kind === 'bus' ? 1.15 : 0.78, hy = a.kind === 'bus' ? 1.0 : 0.75;
          const put = (q, side, col, sc) => { const L = this.carLights; if (L.count >= 400) return; const j = L.count++; this.v.set(q.x + cx * side * half, q.y + hy, q.z - sx * side * half); this.e.set(0, yy, 0); this.q.setFromEuler(this.e); this.s.set(sc, sc, sc); L.setMatrixAt(j, this.m4.compose(this.v, this.q, this.s)); L.setColorAt(j, this.c.setHex(col)); };
          for (const sd of [-1, 1]) put(rear, sd, brake ? 0xff1a1a : 0x7a0c0c, brake ? 1.15 : 0.85);
          if (blink) { const sd = turn > 0 ? -1 : 1; put(rear, sd, 0xffa010, 1.25); put(fr, sd, 0xffa010, 1.25); } // rechts afslaan: rechterkant (−x in lokale assen)
          a.indicator = blink ? (turn > 0 ? 'rechts' : 'links') : a.indicator && Math.abs(turn) > 0.3 && left < 30 ? a.indicator : null; a.brakeLight = brake;
        }
        if (s === a.secs[0] && this.beamOn && (a.kind === 'car' || a.kind === 'bus' || a.kind === 'tram') && this.beams.count < 96 && Math.hypot(fx - player.x, fz - player.z) < 150) {
          const hd2 = this.behind(a, 0, this.tmpBeam || (this.tmpBeam = {})), j = this.beams.count++;
          this.e.set(0, yaw + (s.flip ? Math.PI : 0), 0); this.q.setFromEuler(this.e); this.v.set(hd2.x, hd2.y + 0.07, hd2.z); this.s.set(1, 1, 1);
          this.beams.setMatrixAt(j, this.m4.compose(this.v, this.q, this.s)); this.beams.instanceMatrix.needsUpdate = true;
        }
        const leaves = METRO_LEAVES[s.m];
        // deurwaarschuwing: de laatste 3 s voor het sluiten knipperen oranje lampjes boven de deuren aan de perronkant
        if (leaves && a.doorsOpen && a.wait < 5.5) {
          const W = this.warnMesh || this.makeWarn(), rx = Math.cos(yaw), rz = -Math.sin(yaw), pn = a.platN;
          if (Math.floor(this.clock * 4) % 2) for (const lf of leaves) {
            if (W.count >= 600 || lf.dir < 0 || (pn && lf.side * (rx * pn[0] + rz * pn[1]) <= 0)) continue;
            this.tmpM.makeTranslation(lf.x * 1.01, 2.62, lf.z - 0.33); this.m4b.multiplyMatrices(this.m4, this.tmpM); W.setMatrixAt(W.count++, this.m4b);
          }
          a.doorWarn = true;
        } else a.doorWarn = false;
        if (leaves) {
          // losse deurbladen die opzij schuiven (alleen aan de perronkant)
          const Lm = this.meshes.metroLeaf, rx = Math.cos(yaw), rz = -Math.sin(yaw), pn = a.platN;
          for (const lf of leaves) {
            if (Lm.n >= Lm.max) break;
            const open = !pn || lf.side * (rx * pn[0] + rz * pn[1]) > 0, f = open ? (a.doorF || 0) : 0;
            this.tmpM.makeTranslation(lf.x, 0, lf.z + lf.dir * f * 0.62); this.m4b.multiplyMatrices(this.m4, this.tmpM);
            const j = Lm.n++; for (const m of Object.values(Lm.set)) m.setMatrixAt(j, this.m4b);
          }
        } else if (s.doors && !doorsOpen) { const D = this.meshes[s.doors]; if (D.n < D.max) { const j = D.n++; for (const m of Object.values(D.set)) m.setMatrixAt(j, this.m4); } }
      }
    }
    // verkeerslichten: per richting een lamp (groen, oranje, rood)
    if (this.net.signals && this.net.signals.length) {
      if (!this.sigMesh) {
        this.sigMesh = new THREE.InstancedMesh(new THREE.BoxGeometry(0.35, 0.35, 0.35), new THREE.MeshBasicMaterial({ color: 0xffffff }), 400);
        this.sigMesh.instanceColor = new THREE.InstancedBufferAttribute(new Float32Array(400 * 3), 3); this.sigMesh.frustumCulled = false; this.group.add(this.sigMesh);
      }
      let n = 0;
      for (const sg of this.net.signals) {
        if (n >= 398 || Math.hypot(sg.x - player.x, sg.z - player.z) > 250) continue;
        const off = ((sg.x * 7 + sg.z * 13) % 40 + 40) % 40, ph = (this.clock + off) % 44;
        for (const axis of [0, 1]) {
          const green = axis === 0 ? ph < 19 : (ph >= 22 && ph < 41), amber = axis === 0 ? (ph >= 19 && ph < 22) : ph >= 41;
          this.v.set(sg.x + (axis ? 0 : 0.4), sg.y + 3.1, sg.z + (axis ? 0.4 : 0)); this.q.identity(); this.s.set(1, 1, 1);
          this.sigMesh.setMatrixAt(n, this.m4.compose(this.v, this.q, this.s));
          this.sigMesh.setColorAt(n++, this.c.setHex(green ? 0x22e04a : amber ? 0xffb000 : 0xff2a2a));
        }
      }
      this.sigMesh.count = n; this.sigMesh.instanceMatrix.needsUpdate = true; this.sigMesh.instanceColor.needsUpdate = true;
    }
    // 16.2: uitrijseinen per perronspoor in Grand Central (trein, tram, metro): rood, groen zodra de treindienstleiding
    // de wisselstraat voor het voertuig op dat spoor heeft vrijgegeven (het rijdt pas dan weg; zie gcPickNext)
    this.gcSignals();
    if (this.gcSigs.length) {
      if (!this.gcSigMesh) {
        this.gcSigMesh = new THREE.InstancedMesh(new THREE.BoxGeometry(0.3, 0.3, 0.3), new THREE.MeshBasicMaterial({ color: 0xffffff }), 120);
        this.gcSigMesh.instanceColor = new THREE.InstancedBufferAttribute(new Float32Array(120 * 3), 3); this.gcSigMesh.frustumCulled = false; this.group.add(this.gcSigMesh);
        this.gcPoleMesh = new THREE.InstancedMesh(new THREE.BoxGeometry(0.16, 3.2, 0.16).translate(0, 1.6, 0), new THREE.MeshBasicMaterial({ color: 0x4a525a }), 60); this.gcPoleMesh.frustumCulled = false; this.group.add(this.gcPoleMesh);
      }
      this.gcSignalStates();
      let n = 0, np = 0;
      for (const g of this.gcSigs) {
        const green = g.state === 'groen';
        if (np >= 60 || Math.hypot(g.x - player.x, g.z - player.z) > 300) continue;
        this.q.identity(); this.s.set(1, 1, 1);
        this.v.set(g.x, g.y, g.z); this.gcPoleMesh.setMatrixAt(np++, this.m4.compose(this.v, this.q, this.s));
        for (const [dy, on, col] of [[3.0, !green, 0xff2a2a], [2.6, green, 0x22e04a]]) {
          this.v.set(g.x, g.y + dy, g.z); this.gcSigMesh.setMatrixAt(n, this.m4.compose(this.v, this.q, this.s));
          this.gcSigMesh.setColorAt(n++, this.c.setHex(on ? col : 0x1a1a1a));
        }
      }
      this.gcSigMesh.count = n; this.gcPoleMesh.count = np; this.gcSigMesh.instanceMatrix.needsUpdate = true; this.gcSigMesh.instanceColor.needsUpdate = true; this.gcPoleMesh.instanceMatrix.needsUpdate = true;
    }
    // vrij bestuurde en geparkeerde voertuigen
    this.parked = this.parked.filter(c => c.driving || Math.hypot(c.x - player.x, c.z - player.z) < RANGE + 200);
    for (const c0 of this.parked) for (const c of c0.rear ? [c0, c0.rear] : [c0]) {
      const M = this.meshes[c.m]; if (!M || M.n >= M.max) continue;
      this.e.set(-(c.pitch || 0), c.yaw, c.roll || 0); this.q.setFromEuler(this.e);
      this.v.set(c.x, c.y, c.z); this.s.set(1, 1, 1); this.m4.compose(this.v, this.q, this.s);
      const i = M.n++;
      for (const [kind, m] of Object.entries(M.set)) { if (kind === 'trim' || kind === 'trimLo') continue; m.setMatrixAt(i, this.m4); if (kind === 'paint') m.setColorAt(i, this.c.setHex(c0.color)); }
      this.putTrim(M, false, this.white || (this.white = new THREE.Color(1, 1, 1)));
      // deuren van een zelf bestuurde bus: dicht = deurpanelen tonen
      const D = c.doors && !c0.doorsOpen && this.meshes[c.doors];
      if (D && D.n < D.max) { const j = D.n++; for (const m of Object.values(D.set)) m.setMatrixAt(j, this.m4); }
    }
    if (this.warnMesh) this.warnMesh.instanceMatrix.needsUpdate = true;
    if (this.suitcases) { this.suitcases.count = this.suitN; this.suitcases.instanceMatrix.needsUpdate = true; if (this.suitcases.instanceColor) this.suitcases.instanceColor.needsUpdate = true; }
    if (this.carLights) { this.carLights.instanceMatrix.needsUpdate = true; if (this.carLights.instanceColor) this.carLights.instanceColor.needsUpdate = true; }
    if (this.boxMesh) { this.boxMesh.count = this.boxN; this.boxMesh.instanceMatrix.needsUpdate = true; if (this.boxMesh.instanceColor) this.boxMesh.instanceColor.needsUpdate = true; }
    if (this.signs) for (let i = this.signUsed; i < this.signs.length; i++) this.signs[i].visible = false;
    for (const M of Object.values(this.meshes)) for (const [kind, m] of Object.entries(M.set)) {
      m.count = !M.set.trimLo ? M.n : kind === 'trim' ? M.nHi : kind === 'trimLo' ? M.nLo : M.n;
      m.instanceMatrix.needsUpdate = true; if (m.instanceColor) m.instanceColor.needsUpdate = true;
    }
    for (const [k, m] of Object.entries(P)) {
      m.count = k === 'leg' || k === 'arm' || k === 'shoe' ? pn * 2 : pn;
      m.instanceMatrix.needsUpdate = true; if (m.instanceColor) m.instanceColor.needsUpdate = true;
    }
  }
  dispose() {
    this.group.traverse((o) => { if (o.geometry) o.geometry.dispose(); });
    for (const m of Object.values(this.mats)) m.dispose();
    this.wireMat?.dispose();
    this.scene.remove(this.group);
  }
}
