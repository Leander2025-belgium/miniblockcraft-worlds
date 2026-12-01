// TERRANOVA 17.0 — zelfgebouwde wegen in het verkeersnetwerk (eerst voor de lege bouwwereld, js/flatworld.js).
// Een weg is asfalt met een witte middenstreep (zoals de bouwopdracht 'Leg een weg aan'). De middenstreep is de as:
// rechte stukken langs x of z (onderbroken streep mag, gaten tot 3 m), minstens 6 m lang. Elk stuk krijgt twee
// rijstroken (rechts rijden, 1,5 m naast de as). Kruispunten, T-splitsingen en bochten ontstaan vanzelf: het
// verkeersnet (js/traffic.js Network) koppelt de einden van rijstroken binnen 9 m met een bochtje.
// Een stuk telt alleen als er aan beide kanten van de streep asfalt ligt (minstens 2 m breed per rijstrook): anders
// komt er een duidelijke melding en rijdt er niets (geen auto's door het gras).
// Zonder three.js: werkt op de blokken van één tegel (World.get met lokale coördinaten) en is apart te testen.
import { B } from './blocks.js';

const ROAD = new Set([B.ASPHALT, B.LINE_WHITE, B.BUS_LANE, B.LINE_YELLOW]);
const MIN_LEN = 6, GAP = 3, LANE = 1.5; // onderbroken streep van de wereldbouwer: 3 m wit, 3 m open

// get(x, y, z): blok op lokale coördinaten van de tegel; size: tegelgrootte; y0, y1: hoogtes om te doorzoeken
export function builtRoadPaths(get, size, y0, y1) {
  // 1. middenstreep: wit blok met lucht erboven; per kolom de hoogste
  const line = new Map(), key = (x, z) => x + ',' + z;
  for (let z = 0; z < size; z++) for (let x = 0; x < size; x++) for (let y = y1; y >= y0; y--) {
    const b = get(x, y, z); if (!b) continue;
    if (b === B.LINE_WHITE && !get(x, y + 1, z)) line.set(key(x, z), y);
    break;
  }
  const paths = [], errors = [], segs = [];
  // 2. rechte stukken (gaten tot GAP = 3, hellingen met hoogteverschil tot 1 per stap), langs x en langs z
  const runs = (along) => {
    const done = new Set(), step = along === 'x' ? [1, 0] : [0, 1];
    const nextOf = (x, z, y, dir) => { for (let g = 1; g <= GAP + 1; g++) { const nx = x + step[0] * g * dir, nz = z + step[1] * g * dir, ny = line.get(key(nx, nz)); if (ny !== undefined && Math.abs(ny - y) <= 1) return [nx, nz, ny]; } return null; };
    for (const [k, y] of line) {
      if (done.has(k)) continue;
      const [x, z] = k.split(',').map(Number);
      if (nextOf(x, z, y, -1)) continue;                                  // alleen beginnen aan het begin van een stuk
      const cells = [[x, z, y]]; let c = [x, z, y];
      for (let n; (n = nextOf(c[0], c[1], c[2], 1)); ) { cells.push(n); c = n; }
      for (const q of cells) done.add(key(q[0], q[1]));
      const len = along === 'x' ? c[0] - x + 1 : c[1] - z + 1;
      if (len >= MIN_LEN && cells.length >= len * 0.4) segs.push({ along, cells, len });
    }
  };
  runs('x'); runs('z');
  // kruispunten: waar een stuk langs x en een stuk langs z elkaar kruisen of raken, beide stukken onderbreken, zodat
  // de stroken daar eindigen en beginnen (het verkeersnet koppelt een einde aan een begin: afslaan en rechtdoor)
  const cut = new Map(); const addCut = (S, v) => { if (!cut.has(S)) cut.set(S, []); cut.get(S).push(v); };
  for (const H of segs.filter(q => q.along === 'x')) for (const V of segs.filter(q => q.along === 'z')) {
    const hz = H.cells[0][1], vx = V.cells[0][0], hx0 = H.cells[0][0], hx1 = H.cells[H.cells.length - 1][0], vz0 = V.cells[0][1], vz1 = V.cells[V.cells.length - 1][1];
    if (vx >= hx0 - 9 && vx <= hx1 + 9 && hz >= vz0 - 9 && hz <= vz1 + 9) { addCut(H, vx); addCut(V, hz); } // marge: de as loopt niet altijd door tot in het midden
  }
  for (const [S, cs] of cut) {
    const ax = S.along === 'x', parts = []; let cur = [];
    for (const q of S.cells) { const v = ax ? q[0] : q[1]; if (cs.some(c => Math.abs(v - c) <= 4)) { if (cur.length) parts.push(cur); cur = []; } else cur.push(q); }
    if (cur.length) parts.push(cur);
    segs.splice(segs.indexOf(S), 1, ...parts.filter(P => (ax ? P[P.length - 1][0] - P[0][0] : P[P.length - 1][1] - P[0][1]) >= 2).map(P => ({ along: S.along, cells: P, len: (ax ? P[P.length - 1][0] - P[0][0] : P[P.length - 1][1] - P[0][1]) + 1 })));
  }
  // 3. per stuk: asfalt aan beide kanten? dan twee rijstroken die de hoogte van de as volgen
  for (const S of segs) {
    let ok = 0, tot = 0;
    for (const [cx, cz, cy] of S.cells) for (const s of [-2, -1, 1, 2]) {
      const qx = S.along === 'x' ? cx : cx + s, qz = S.along === 'x' ? cz + s : cz; tot++;
      if (qx >= 0 && qz >= 0 && qx < size && qz < size && ROAD.has(get(qx, cy, qz))) ok++;
    }
    const m = S.cells[S.cells.length >> 1];
    if (ok < tot * 0.8) { errors.push({ x: m[0] + 0.5, z: m[1] + 0.5, why: 'geen asfalt aan beide kanten van de middenstreep (minstens 2 m per rijstrook)' }); continue; }
    // punten om de 3 m (en de einden een halve meter verder, zodat einden van stroken elkaar op een kruispunt vinden)
    const P = S.cells.filter((_, i) => i % 3 === 0 || i === S.cells.length - 1), ax = S.along === 'x';
    const pt = (q, side, ext) => ax ? [q[0] + 0.5 + ext, q[1] + 0.5 + side * LANE, q[2]] : [q[0] + 0.5 + side * LANE, q[1] + 0.5 + ext, q[2]];
    const lane = (side, rev) => { const L = []; P.forEach((q, i) => L.push(...pt(q, side, i === 0 ? -1 : i === P.length - 1 ? 1 : 0))); if (!rev) return L; const R = []; for (let i = L.length - 3; i >= 0; i -= 3) R.push(L[i], L[i + 1], L[i + 2]); return R; };
    // rechts rijden: oostwaarts op +z, westwaarts op -z; zuidwaarts op -x, noordwaarts op +x
    if (ax) { paths.push({ type: 'car', built: true, pts: lane(1, false) }, { type: 'car', built: true, pts: lane(-1, true) }); }
    else { paths.push({ type: 'car', built: true, pts: lane(-1, false) }, { type: 'car', built: true, pts: lane(1, true) }); }
  }
  return { paths, errors, segments: segs.length };
}

// alle tegels van de wereld: zelfgebouwde wegen bijwerken (alleen tegels die veranderd zijn)
// ---------- TERRANOVA 17.0: zelfgebouwd spoor (zoals het gereedschap 'spoor' van de wereldbouwer het legt) ----------
// Een spoor is ballast met twee spoorstaven (metaal) erop, 1 m links en rechts van de as; de as is ballast zonder staaf.
// Rechte stukken langs x of z (minstens 10 m), hellingen tot 1 blok per stap. Vrijprofiel: boven het spoor 5 m vrij en
// 2 m opzij; anders een melding en geen treinen. Stukken die in elkaars verlengde liggen (ook over een tegelgrens)
// koppelt het verkeersnet vanzelf; kruisende sporen worden niet gekoppeld (kruising zonder wissel).
export function builtRailPaths(get, size, y0, y1) {
  const axis = new Map(), key = (x, z) => x + ',' + z, paths = [], errors = [], segs = [];
  // van onder naar boven: wat er boven het spoor staat, verbergt het spoor niet (dat is juist een fout in het vrijprofiel)
  for (let z = 1; z < size - 1; z++) for (let x = 1; x < size - 1; x++) for (let y = y0; y <= y1; y++) {
    if (get(x, y, z) !== B.BALLAST || get(x, y + 1, z) === B.METAL) continue;
    const alongX = get(x, y + 1, z - 1) === B.METAL && get(x, y + 1, z + 1) === B.METAL, alongZ = get(x - 1, y + 1, z) === B.METAL && get(x + 1, y + 1, z) === B.METAL;
    if (alongX || alongZ) axis.set(key(x, z), { y, ax: alongX ? 'x' : 'z' });
  }
  for (const along of ['x', 'z']) {
    const step = along === 'x' ? [1, 0] : [0, 1], done = new Set();
    const nextOf = (x, z, y, dir) => { for (let g = 1; g <= 2; g++) { const q = axis.get(key(x + step[0] * g * dir, z + step[1] * g * dir)); if (q && q.ax === along && Math.abs(q.y - y) <= 1) return [x + step[0] * g * dir, z + step[1] * g * dir, q.y]; } return null; };
    for (const [k, q] of axis) {
      if (q.ax !== along || done.has(k)) continue; const [x, z] = k.split(',').map(Number);
      if (nextOf(x, z, q.y, -1)) continue;
      const cells = [[x, z, q.y]]; let c = cells[0];
      for (let n; (n = nextOf(c[0], c[1], c[2], 1)); ) { cells.push(n); c = n; }
      for (const r of cells) done.add(key(r[0], r[1]));
      if (cells.length >= 10) segs.push({ along, cells });
    }
  }
  for (const S of segs) {
    const ax = S.along === 'x'; let blocked = null;
    for (const [cx, cz, cy] of S.cells) { for (let s = -2; s <= 2 && !blocked; s++) for (let y = cy + 2; y <= cy + 5; y++) { const qx = ax ? cx : cx + s, qz = ax ? cz + s : cz; const b = qx >= 0 && qz >= 0 && qx < size && qz < size ? get(qx, y, qz) : 0; if (b && b !== B.LAMP && b !== B.POST) { blocked = [cx, cz, y - cy]; break; } } if (blocked) break; }
    if (blocked) { errors.push({ x: blocked[0] + 0.5, z: blocked[1] + 0.5, why: `vrijprofiel: een blok ${blocked[2]} m boven het spoor (5 m vrij nodig, 2 m opzij)` }); continue; }
    const P = S.cells.filter((_, i) => i % 4 === 0 || i === S.cells.length - 1), pts = [];
    P.forEach((q, i) => { const e = i === 0 ? -0.5 : i === P.length - 1 ? 0.5 : 0; pts.push(ax ? q[0] + 0.5 + e : q[0] + 0.5, ax ? q[1] + 0.5 : q[1] + 0.5 + e, q[2]); });
    paths.push({ type: 'train', built: true, pts });
  }
  return { paths, errors, segments: segs.length };
}

export class BuiltRoads {
  constructor(game, { y0, y1 }) { this.g = game; this.y0 = y0; this.y1 = y1; this.dirty = new Set(); this.t = 0; this.stats = { stukken: 0, rijstroken: 0, fouten: 0 }; this.lastErr = ''; this.byTile = new Map(); }
  mark(x, z) { const T = this.g.tiled && this.g.tiled.spec.tile || 128; for (const [dx, dz] of [[0, 0], [-3, 0], [3, 0], [0, -3], [0, 3]]) this.dirty.add(Math.floor((x + dx) / T) + ',' + Math.floor((z + dz) / T)); this.t = 0; } // ook de buurtegel als je aan de rand bouwt
  tileOf(k) { const [tx, tz] = k.split(',').map(Number); for (const t of this.g.world.tiles.values()) if (t.tx === tx && t.tz === tz) return t; return null; }
  update(dt) {
    if (!this.dirty.size) return; this.t += dt; if (this.t < 1.2) return; // even wachten tot de speler klaar is met bouwen
    const errs = [];
    for (const k of this.dirty) {
      const t = this.tileOf(k); if (!t || !t.w || !t.w.vox) continue;
      const w = t.w, gw = (x, y, z) => w.get(x, y, z), r = builtRoadPaths(gw, w.size, this.y0, this.y1), rr = builtRailPaths(gw, w.size, this.y0, this.y1);
      r.rail = rr; r.errors = [...r.errors, ...rr.errors];
      t.paths = [...(t.paths || []).filter(p => !p.built), ...r.paths, ...rr.paths];
      this.byTile.set(k, r); for (const e of r.errors) errs.push({ ...e, x: e.x + t.ox, z: e.z + t.oz });
    }
    this.dirty.clear(); this.t = 0;
    let s = 0, l = 0, f = 0, sp = 0; for (const r of this.byTile.values()) { s += r.segments; l += r.paths.length; f += r.errors.length; sp += r.rail ? r.rail.paths.length : 0; } this.stats = { stukken: s, rijstroken: l, fouten: f, sporen: sp };
    this.g.trafficDirty = true;
    const e0 = errs[0], kind = e0 && /vrijprofiel/.test(e0.why) ? '🚆 Spoor' : '🛣 Weg';
    const msg = e0 ? `${kind} niet in gebruik bij x ${Math.round(e0.x)}, z ${Math.round(e0.z)}: ${e0.why}` : l || sp ? `${l ? `🛣 ${l / 2} zelfgebouwde weg${l > 2 ? 'en' : ''}` : ''}${l && sp ? ' en ' : ''}${sp ? `🚆 ${sp} spoorstuk${sp > 1 ? 'ken' : ''}` : ''} in gebruik door het verkeer` : '';
    if (msg && msg !== this.lastErr) { this.lastErr = msg; this.g.toast?.(msg, 4500); }
  }
}
