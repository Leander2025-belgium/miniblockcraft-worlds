// TERRANOVA 17.0 — Terranova Express TX17: het referentietreinmodel (fase 8).
// Een hogesnelheidstrein met een echte gebogen doorsnede in plaats van dozen: de bak is een profiel (licht ingesnoerde
// zijwanden, afgerond dak, schortplaat) dat over de lengte wordt doorgetrokken, en de neus is hetzelfde profiel dat
// over 6 m vloeiend smaller en lager wordt (loft). Daarop: een gebogen voorruit, ledlichtbanden, beklede draaistellen
// met wielschijven en remmen, een enkelarmige pantograaf met isolatoren, balgen tussen de rijtuigen, pluggende deuren
// met een ledrand, vlakke ramen met een donkere ramenband, en achter de voorruit een bestuurderscabine (lessenaar,
// schermen, stoel). Drie detailniveaus: volledig (dichtbij), midden (vanaf MID_DIST: profiel met weinig hoeken,
// ramenband, draaistellen als blok) en de bestaande eenvoudige doos (vanaf LOD_DIST in js/trainshell.js).
// Assenstelsel zoals js/trainshell.js: x -2..2, y 0..6, z -L/2..L/2, voorkant = +z.
import * as THREE from 'three';
import { Parts } from './vehicles.js';

export const MID_DIST = 160;
const GLASS = 0x18222d, BAND = 0x1a1d21, DARK = 0x222428, BOGIE = 0x2b2d31, STEEL = 0x9aa1a9, ROOF = 0xc9ced3, HEAD = 0xfff6e0, TAIL = 0xd0181c;
const YB = 1.0; // onderkant van de bak

// halve doorsnede (x >= 0) van onder het midden over de zijwand naar de nok
const HALF = [[0, YB], [1.82, YB], [1.97, 1.14], [2.03, 1.55], [2.04, 2.6], [2.03, 3.6], [1.99, 4.35], [1.88, 4.86], [1.62, 5.2], [1.2, 5.42], [0.6, 5.52], [0, 5.55]];
// volledige ring (tegen de klok in gezien van voren): rechterkant omhoog, linkerkant omlaag
function ring(half, step) {
  const pts = [];
  for (let i = 0; i < half.length - 1; i++) {
    const [x0, y0] = half[i], [x1, y1] = half[i + 1], n = step ? Math.max(1, Math.ceil(Math.hypot(x1 - x0, y1 - y0) / step)) : 1;
    for (let k = 0; k < n; k++) pts.push([x0 + (x1 - x0) * k / n, y0 + (y1 - y0) * k / n]);
  }
  pts.push(half[half.length - 1]);
  const right = pts, left = pts.slice(1, -1).reverse().map(([x, y]) => [-x, y]);
  return [...right, ...left]; // gesloten: na de laatste komt weer de eerste
}
const FINE = ring(HALF, 0.28), COARSE = ring(HALF, 0);
// halve breedte van het profiel op hoogte y (voor het plaatsen van onderdelen op de neus)
function halfW(y) {
  if (y < YB || y > HALF[HALF.length - 1][1]) return -1;
  for (let i = 0; i < HALF.length - 1; i++) { const [x0, y0] = HALF[i], [x1, y1] = HALF[i + 1]; if (y >= y0 && y <= y1 && y1 > y0) return x0 + (x1 - x0) * (y - y0) / (y1 - y0); }
  return 0;
}
// neusvorm: t = 0 aan de bak, 1 aan de punt
const NOSE = 6.0;
const sxN = (t) => Math.max(0.1, Math.sqrt(Math.max(0, 1 - Math.pow(t, 2.3))));
const syN = (t) => 1 - 0.84 * Math.pow(t, 1.55);
const dyN = (t) => -0.12 * t * t; // de punt zakt iets, de schortplaat loopt onder de buffers door
// is (x, y) binnen de doorsnede op neuspositie t?
function insideAt(t, x, y) { const s = sxN(t), v = syN(t), y0 = YB + (y - YB - dyN(t)) / v; const w = halfW(y0); return w >= 0 && Math.abs(x) <= w * s; }
// z van het neusoppervlak voor punt (x, y): de grootste t waarbij het punt nog binnen de doorsnede valt
function noseT(x, y) { let lo = 0, hi = 1; if (!insideAt(0, x, y)) return -1; for (let i = 0; i < 24; i++) { const m = (lo + hi) / 2; if (insideAt(m, x, y)) lo = m; else hi = m; } return lo; }

// loft: ringen (lijst van [x, y]) op opeenvolgende z, met een transformatie per ring; sel = welke profielpunten (open strook)
function loft(prof, stations, sel = null, grow = 0) {
  const idx = sel ? prof.map((_, i) => i).filter(i => sel(prof[i][0], prof[i][1])) : prof.map((_, i) => i);
  const closed = !sel, n = idx.length, pos = [], index = [];
  for (const st of stations) for (const i of idx) {
    const [x, y] = prof[i], cx = 0, cy = 3.2;
    let X = x * st.sx, Y = YB + (y - YB) * st.sy + st.dy;
    if (grow) { const dx = X - cx, dy = Y - cy, l = Math.hypot(dx, dy) || 1; X += dx / l * grow; Y += dy / l * grow; }
    pos.push(X, Y, st.z);
  }
  const segs = closed ? n : n - 1;
  for (let r = 0; r < stations.length - 1; r++) for (let k = 0; k < segs; k++) {
    // alleen opeenvolgende profielpunten verbinden (een selectie kan gaten hebben)
    if (!closed && idx[k + 1] !== idx[k] + 1) continue;
    const a = r * n + k, b = r * n + (k + 1) % n, c = (r + 1) * n + k, d = (r + 1) * n + (k + 1) % n;
    index.push(a, b, c, b, d, c);
  }
  const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setIndex(index);
  return g;
}
// deksel: waaier vanuit het midden van een ring (front = normaal naar +z)
function cap(prof, st, front) {
  const pos = [0, YB + 2.2 * st.sy + st.dy, st.z], index = [];
  for (const [x, y] of prof) pos.push(x * st.sx, YB + (y - YB) * st.sy + st.dy, st.z);
  const n = prof.length;
  for (let i = 0; i < n; i++) { const a = 1 + i, b = 1 + (i + 1) % n; if (front) index.push(0, a, b); else index.push(0, b, a); }
  const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3)); g.setIndex(index);
  return g;
}
const st = (z, t = 0) => ({ z, sx: t ? sxN(t) : 1, sy: t ? syN(t) : 1, dy: t ? dyN(t) : 0 });
const noseStations = (z0, n) => Array.from({ length: n + 1 }, (_, i) => { const t = i / n; return st(z0 + t * NOSE, t); });

// draaistel met wielschijven, remklauwen, veren en een kleine schort (draait apart mee in bochten)
function bogie() {
  const B = new Parts();
  B.box('trim', 2.7, 0.32, 3.0, 0, 0.62, 0, BOGIE);
  for (const wz of [1.25, -1.25]) {
    for (const wx of [1.05, -1.05]) {
      B.wheel(0.46, 0.15, wx, 0.46, wz, 0x34373c, 18);
      const disc = new THREE.CylinderGeometry(0.33, 0.33, 0.05, 18); disc.rotateZ(Math.PI / 2); disc.translate(wx * 0.7, 0.46, wz); B.add('trim', disc, 0x8a8f96); // remschijf op de as
      B.box('trim', 0.14, 0.3, 0.22, wx * 0.7, 0.62, wz + 0.3, 0x1a1b1d);                     // remklauw
      B.box('trim', 0.24, 0.24, 0.34, wx * 1.32, 0.46, wz, 0x1c1d20);                         // asbus
    }
    B.box('trim', 1.9, 0.09, 0.09, 0, 0.46, wz, STEEL);                                       // as
  }
  for (const sx of [1, -1]) {
    B.box('trim', 0.14, 0.26, 3.1, sx * 1.38, 0.66, 0, 0x3a3d42);                             // langsligger
    for (const z of [-1.25, 1.25]) { const sp = new THREE.CylinderGeometry(0.12, 0.12, 0.3, 10); sp.translate(sx * 1.38, 0.92, z); B.add('trim', sp, 0x6b7077); } // primaire veren
    const air = new THREE.CylinderGeometry(0.26, 0.26, 0.24, 14); air.translate(sx * 1.0, 0.92, 0); B.add('trim', air, 0x151618); // luchtvering
  }
  B.box('trim', 0.5, 0.18, 0.5, 0, 0.82, 1.62, 0x151618);                                    // baanruimer/antenne
  return B;
}
function bogieMid() { const B = new Parts(); B.box('trim', 2.8, 0.8, 3.2, 0, 0.6, 0, BOGIE); for (const wz of [1.25, -1.25]) for (const wx of [1.05, -1.05]) B.wheel(0.46, 0.15, wx, 0.46, wz, 0x34373c, 8); return B; }

// enkelarmige stroomafnemer (oorsprong op de voet; schaalt in y om te zakken)
function pantograph() {
  const PG = new Parts();
  const low = new THREE.BoxGeometry(0.09, 0.09, 1.7); low.rotateX(-0.42); low.translate(0, 0.36, -0.15); PG.add('trim', low, STEEL);
  const up = new THREE.BoxGeometry(0.06, 0.06, 1.75); up.rotateX(0.5); up.translate(0, 1.0, 0.0); PG.add('trim', up, STEEL);
  const rod = new THREE.BoxGeometry(0.03, 0.03, 1.7); rod.rotateX(-0.42); rod.translate(0.12, 0.4, -0.12); PG.add('trim', rod, 0x6b7077);
  PG.box('trim', 1.9, 0.06, 0.1, 0, 1.4, -0.75, DARK);                                         // sleepstuk
  for (const sx of [1, -1]) { const horn = new THREE.BoxGeometry(0.3, 0.05, 0.08); horn.rotateZ(sx * 0.6); horn.translate(sx * 1.05, 1.32, -0.75); PG.add('trim', horn, DARK); }
  PG.box('trim', 0.16, 0.12, 0.3, 0, 1.33, -0.75, 0x6b7077);
  return PG;
}

// het hele model. d = rijtuig (type txCab of txMid, L, doors), c1 = hoofdkleur, c2 = bijkleur
export function txShell(d, c1, c2, key, lodParts) {
  const L = d.L, hz = L / 2, cab = d.type === 'txCab';
  const P = new Parts(), M = new Parts();
  const zNose = cab ? hz - NOSE : hz;                     // waar de neus begint (cabine aan +z)
  // ---- bak: doorlopend profiel en deksels ----
  P.add('paint', loft(FINE, [st(-hz + 0.15), st(zNose)]), c1);
  M.add('paint', loft(COARSE, [st(-hz + 0.15), st(zNose)]), c1);
  P.add('trim', cap(FINE, st(-hz + 0.15), false), DARK); M.add('trim', cap(COARSE, st(-hz + 0.15), false), DARK);
  if (cab) {
    P.add('paint', loft(FINE, noseStations(zNose, 14)), c1);
    P.add('paint', cap(FINE, st(hz, 1), true), c1);
    M.add('paint', loft(COARSE, noseStations(zNose, 4)), c1); M.add('paint', cap(COARSE, st(hz, 1), true), c1);
    // gebogen voorruit: een strook van hetzelfde neusoppervlak, iets naar buiten
    const glassStations = noseStations(zNose, 14).filter((s, i) => i >= 1 && i <= 7);
    P.add('trim', loft(FINE, glassStations, (x, y) => y >= 3.75 && Math.abs(x) <= 1.95, 0.025), GLASS);
    M.add('trim', loft(COARSE, glassStations.filter((_, i) => i % 2 === 0), (x, y) => y >= 3.6 && Math.abs(x) <= 2.0, 0.03), GLASS);
    // sierlijn in de bijkleur over de flanken naar de punt, en de schortplaat onderaan
    P.add('paint', loft(FINE, noseStations(zNose, 14), (x, y) => y >= 1.5 && y <= 2.0 && x > 0, 0.012), c2);
    P.add('paint', loft(FINE, noseStations(zNose, 14), (x, y) => y >= 1.5 && y <= 2.0 && x < 0, 0.012), c2);
    P.add('trim', loft(FINE, noseStations(zNose, 14), (x, y) => y <= 1.2, 0.015), DARK);
    // lichten op het neusoppervlak: ledbanden (koplicht) en sluitlichten
    const onNose = (x, y) => { const t = noseT(x, y); return zNose + t * NOSE; };
    for (const sx of [1, -1]) {
      for (let k = 0; k < 4; k++) { const x = sx * (0.7 + k * 0.17), y = 2.25 + k * 0.05; P.box('light', 0.16, 0.07, 0.12, x, y, onNose(x, y) - 0.03, HEAD); }
      const xt = sx * 1.05, yt = 2.0; P.box('light', 0.18, 0.1, 0.1, xt, yt, onNose(xt, yt) - 0.03, TAIL);
    }
    P.box('light', 0.32, 0.12, 0.1, 0, 4.05, onNose(0, 4.05) - 0.1, HEAD);                     // seinlicht boven de ruit
    P.box('trim', 0.9, 0.42, 0.25, 0, 1.25, hz - 0.15, 0x121315);                              // koppelingsklep in de punt
    // bestuurderscabine achter de voorruit: lessenaar, schermen, stoel, achterwand
    P.inner(() => {
      const zc = zNose + 1.0;
      P.box('trim', 3.2, 0.06, 2.6, 0, 1.9, zc + 0.6, 0x2c3036);                                // vloer
      P.box('trim', 2.6, 0.75, 0.8, 0, 2.45, zc + 1.55, 0x3b4048, { sx: 0.95, front: 0.2 });     // lessenaar
      for (const sx of [0.6, -0.6]) P.box('light', 0.55, 0.32, 0.04, sx, 2.95, zc + 1.3, 0x3d7bd9); // schermen
      P.box('light', 0.3, 0.2, 0.04, 0, 2.95, zc + 1.3, 0x52c27a);
      P.box('trim', 0.55, 0.12, 0.55, 0.45, 2.4, zc + 0.5, 0x23262b).box('trim', 0.55, 0.8, 0.1, 0.45, 2.85, zc + 0.22, 0x23262b); // stoel
      P.box('trim', 3.6, 3.0, 0.08, 0, 3.4, zNose - 0.05, 0x2a2d33);                            // achterwand met deur
      P.box('light', 1.2, 0.04, 0.3, 0, 4.6, zc + 0.6, 0xe9eef5);                               // plafondlicht
    });
  } else {
    P.add('trim', cap(FINE, st(hz - 0.15), true), DARK); M.add('trim', cap(COARSE, st(hz - 0.15), true), DARK);
  }
  // ---- ramenband, ramen met stijlen, sierlijn, deuren ----
  const z0 = -hz + 0.6, z1 = cab ? zNose - 0.3 : hz - 0.6, bl = z1 - z0, bc = (z0 + z1) / 2;
  const doorsZ = d.doors.map(z => z - hz + 0.5);
  for (const sx of [1, -1]) {
    P.box('trim', 0.03, 1.25, bl, sx * 2.04, 3.62, bc, BAND);                                 // donkere ramenband
    M.box('win', 0.05, 1.0, bl, sx * 2.04, 3.62, bc, 0xffe9c4);
    for (let z = z0 + 0.4; z < z1 - 1.8; z += 1.95) {
      if (doorsZ.some(dz => Math.abs(z + 0.85 - dz) < 1.5)) continue;
      P.box('win', 0.04, 0.95, 1.7, sx * 2.055, 3.62, z + 0.85, 0xffe9c4);                    // vlakke ruit
    }
    P.box('paint', 0.025, 0.16, bl, sx * 2.05, 1.75, bc, c2);                                  // sierlijn
    P.box('paint', 0.025, 0.05, bl, sx * 2.05, 1.95, bc, c2);
    for (const dz of doorsZ) {
      P.box('trim', 0.03, 2.45, 1.75, sx * 2.045, 2.4, dz, DARK);                               // deuropening
      P.box('light', 0.03, 0.06, 1.75, sx * 2.05, 3.66, dz, 0x58d16e);                          // ledrand (groen = vrij)
      P.box('trim', 0.12, 0.08, 1.0, sx * 2.05, 1.08, dz, STEEL);                               // opstap
    }
  }
  // ---- onderkant: schorten over de draaistellen, apparatenkasten, balgen ----
  const bogieZ = cab ? [zNose - 2.4, -hz + 3.2] : [hz - 3.2, -hz + 3.2];
  for (const bz of bogieZ) for (const sx of [1, -1]) { P.box('paint', 0.06, 0.36, 3.5, sx * 1.95, 1.08, bz, c1); M.box('paint', 0.06, 0.36, 3.5, sx * 1.95, 1.08, bz, c1); }
  for (let z = bogieZ[1] + 2.6; z < bogieZ[0] - 2.6; z += 2.2) P.box('trim', 3.2, 0.5, 1.8, 0, 0.75, z, 0x2e3136);
  P.box('trim', 3.4, 0.12, L - 2, 0, 0.98, 0, 0x2a2c30);
  const ends = cab ? [-hz] : [-hz, hz];
  for (const ez of ends) {
    const s = Math.sign(ez);
    for (let r = 0; r < 4; r++) P.box('trim', 2.9 - (r % 2) * 0.1, 3.9 - (r % 2) * 0.1, 0.07, 0, 3.15, ez + s * (0.02 + r * 0.06), r % 2 ? 0x2c2e31 : 0x17181a); // balg
    M.box('trim', 2.8, 3.8, 0.2, 0, 3.15, ez, 0x17181a);
  }
  // ---- dak: kap voor de stroomafnemer, airco's met roosters, dakleiding ----
  let panto = null, pantoAt = null;
  if (cab) {
    const pz = -hz + 4.2;
    P.box('trim', 2.2, 0.16, 3.4, 0, 5.56, pz, 0x7d838a, { sx: 0.9 });
    for (const x of [0.6, -0.6]) for (const z of [-0.9, 0.9]) { const iso = new THREE.CylinderGeometry(0.09, 0.12, 0.3, 10); iso.translate(x, 5.78, pz + z); P.add('trim', iso, 0x8c3b2a); } // isolatoren
    panto = pantograph(); pantoAt = [0, 5.7, pz];
    P.box('trim', 0.14, 0.12, L * 0.55, 0.5, 5.6, -hz + L * 0.33, 0x6b7077);                 // dakleiding
  }
  for (const z of cab ? [2.0, -4.5] : [-6, 6]) { P.box('trim', 2.4, 0.3, 2.6, 0, 5.58, z, ROOF, { sx: 0.92, front: 0.15, back: 0.15 }); for (let k = -1; k <= 1; k++) P.box('trim', 1.8, 0.02, 0.06, 0, 5.74, z + k * 0.6, 0x50555b); }
  // ---- deurbladen: volgen de bak, met raam en handgreep ----
  const D = new Parts(); D.box('paint', 0.06, 2.35, 0.82, 0, 0, 0, c1); D.box('trim', 0.07, 0.95, 0.5, 0, 0.42, 0, GLASS); D.box('trim', 0.08, 0.3, 0.04, 0, -0.1, -0.3, STEEL);
  const B = bogie(), BM = bogieMid();
  // middenniveau: bak, ramenband, schorten, balgen en draaistellen als blok (geen interieur, lichten, dakdetails)
  for (const bz of bogieZ) M.box('trim', 2.8, 0.8, 3.2, 0, 0.6, bz, BOGIE);
  void BM;
  return { body: P.done(), door: D.done(), doorsZ, key, c1, bogie: B.done(), bogieZ, panto: panto ? panto.done() : null, pantoAt, lod: lodParts(L, c1, false), mid: M.done(),
    signAt: cab ? [0, 4.62, zNose + noseT(0, 4.75) * NOSE - 0.22] : null, signTilt: cab ? -0.55 : 0 };
}
// voor tools/check-tx17.mjs: de gebogen bak en neus apart controleren (vlakken naar buiten)
export const _test = { loft, cap, FINE, st, noseStations, NOSE };
