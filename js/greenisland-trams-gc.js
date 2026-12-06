// TERRANOVA 18.2 (voorstel, geen canon): tramlijnen T16–T20 vanaf het tramstation van Munkbay Grand Central.
// Elke lijn keert op een eigen perronpaar (sporen op 3,1 m van het eilandperron) in de hal op straatniveau, rijdt door de
// noordgevel (+z) over de straat langs het station (x 130684,5) naar de Stationsboulevard (laan z 27931,5) en sluit
// daar aan op een bestaande tramas. De sporen in de laan liggen er al (tramzone); hoogte = straatniveau.
import * as GC from './greenisland-gc.js';
import { rawHeight } from './greenisland-terrain.js';
import { G } from './greenisland-data.js';
import { TRAMS } from './greenisland-trams.js';

const STREET_X = GC.CX + 184.5;          // straat (12 m) in het verlengde van perronpaar 3
const AV_Z = 27931.5, AV_X = 130931.5;     // Stationsboulevard (oost-west) en Centraallaan (noord-zuid)
export const GC_TRAM_FAN = GC.TRAM_FAN_O; // vanaf hier (o) waaieren de perronsporen naar de straat
export const GC_TRAM_STOP_O = -37;        // midden van de halte in de hal
export const GC_TRAM_TRACK = 3.1;         // halve spoorafstand aan de eilandperrons
const pairX = (j) => GC.CX + GC.TRAM.xr0 + j * 9.4 + 4.7;

const DEF = [
  { id: 'T16', pair: 0, color: '#2e3192', name: 'T16 Grand Central – Eikenlaan', via: [[129971.5, AV_Z], [129971.5, 32346]], join: 'T13', after: (s) => s.z > AV_Z + 250 },
  { id: 'T17', pair: 1, color: '#006837', name: 'T17 Grand Central – Lindelaan', via: [[129491.5, AV_Z], [129491.5, 32586]], join: 'T12', after: (s) => s.z > AV_Z + 250 },
  { id: 'T18', pair: 2, color: '#c1272d', name: 'T18 Grand Central – Parlementsboulevard', via: [[AV_X, AV_Z], [AV_X, 29371.5], [127106, 29371.5]], join: 'T14', after: (s) => s.x < AV_X - 60 },
  { id: 'T19', pair: 3, color: '#662d91', name: 'T19 Grand Central – Zonneboulevard', via: [[AV_X, AV_Z], [AV_X, 29851.5], [125306, 29851.5]], join: 'T6', after: (s) => s.x < AV_X - 60 },
  { id: 'T20', pair: 4, color: '#808285', name: 'T20 Grand Central – Havenboulevard', via: [[AV_X, AV_Z], [AV_X, 30811.5], [125786, 30811.5]], join: 'T10', after: (s) => s.x < AV_X - 60 },
];
const CROSS = { 28411.5: 'Hotelplein', 28891.5: 'Galerijplein', 29371.5: 'Parlementsboulevard', 29851.5: 'Zonneboulevard', 30331.5: 'Sterrenboulevard', 30811.5: 'Havenboulevard' };

// hoogte van de tram: in het station de vloer (GL), daarbuiten de straat, met een helling van hoogstens 4 % bij de gevel
export function gcTramY(x, z) {
  const o = z - GC.CZ;
  if (GC.inStation(x, z)) return GC.GL;
  const g = Math.round(G + rawHeight(x, z)), d = Math.max(0, o - GC.SB.o1);
  return Math.abs(g - GC.GL) <= d * 0.04 ? g : GC.GL + Math.sign(g - GC.GL) * Math.floor(d * 0.04);
}

// tracé verdichten (om de 4 m) met cirkelbogen in de hoeken (straal 25 m, of kleiner als de rechte stukken kort zijn)
function dense(pts, R = 25) {
  const out = [pts[0]], push = (x, z) => { const l = out[out.length - 1]; if (Math.hypot(x - l[0], z - l[1]) >= 3.9) out.push([x, z]); };
  let cur = pts[0];
  for (let i = 1; i < pts.length; i++) {
    const b = pts[i], c = pts[i + 1];
    const l1 = Math.hypot(b[0] - cur[0], b[1] - cur[1]), u1 = [(b[0] - cur[0]) / l1, (b[1] - cur[1]) / l1];
    let r = 0, u2 = null, th = 0;
    if (c) { const l2 = Math.hypot(c[0] - b[0], c[1] - b[1]); u2 = [(c[0] - b[0]) / l2, (c[1] - b[1]) / l2]; th = Math.acos(Math.max(-1, Math.min(1, u1[0] * u2[0] + u1[1] * u2[1]))); r = th > 0.01 ? Math.min(R * Math.tan(th / 2), l1 / 2, l2 / 2) : 0; }
    const ex = b[0] - u1[0] * r, ez = b[1] - u1[1] * r;
    const L = Math.hypot(ex - cur[0], ez - cur[1]); for (let s = 4; s < L; s += 4) push(cur[0] + u1[0] * s, cur[1] + u1[1] * s);
    push(ex, ez);
    if (r > 0) { const rad = r / Math.tan(th / 2), side = Math.sign(u1[0] * u2[1] - u1[1] * u2[0]), cx = ex - u1[1] * rad * side, cz = ez + u1[0] * rad * side;
      const a0 = Math.atan2(ez - cz, ex - cx), n = Math.max(2, Math.ceil(rad * th / 4));
      for (let k = 1; k <= n; k++) { const a = a0 + side * th * k / n; push(cx + Math.cos(a) * rad, cz + Math.sin(a) * rad); }
      cur = [b[0] + u2[0] * r, b[1] + u2[1] * r]; push(cur[0], cur[1]);
    } else cur = b;
  }
  const last = pts[pts.length - 1]; if (out[out.length - 1] !== last) out.push(last);
  return out;
}
export const GC_TRAM_IDS = [];
for (const d of DEF) {
  const base = TRAMS[d.join]; if (!base) continue;
  const x0 = pairX(d.pair), zIn = GC.CZ + GC.O_MIN + 6, zFan = GC.CZ + GC_TRAM_FAN, zGate = GC.CZ + GC.SB.o1 + 4;
  const pts = dense([[x0, zIn], [x0, zFan], [STREET_X, zGate], [STREET_X, AV_Z], ...d.via]);
  const stops = [{ name: 'Munkbay Grand Central (tram)', x: x0, z: GC.CZ + GC_TRAM_STOP_O }];
  // tussenhaltes op de nieuwe stukken: aan de kruising met de Stationsboulevard en op de Centraallaan
  if (d.via[0][0] === AV_X) {
    stops.push({ name: 'Stationsboulevard / Centraallaan', x: AV_X, z: AV_Z });
    for (const [zc, n] of Object.entries(CROSS)) if (+zc > AV_Z + 100 && +zc < d.via[1][1] - 100) stops.push({ name: 'Centraallaan / ' + n, x: AV_X, z: +zc });
    stops.push({ name: 'Centraallaan / ' + (CROSS[d.via[1][1]] || 'Kruispunt'), x: AV_X + 0, z: d.via[1][1] });
  } else stops.push({ name: 'Stationsboulevard / ' + base.avenue, x: d.via[0][0], z: AV_Z });
  for (const s of base.stops) if (d.after(s)) stops.push(s);
  // ys per 8 m langs de polylijn (green-net zet de hoogte daarna per punt opnieuw met yAt)
  const ys = []; let s = 0;
  for (let i = 1; i < pts.length; i++) { const [ax, az] = pts[i - 1], [bx, bz] = pts[i], l = Math.hypot(bx - ax, bz - az); for (; s <= l; s += 8) ys.push(gcTramY(ax + (bx - ax) * s / l, az + (bz - az) * s / l)); s -= l; }
  TRAMS[d.id] = { name: d.name, color: d.color, avenue: base.avenue, pts, ys, stops, gc: { pair: d.pair, x0 }, yAt: gcTramY };
  GC_TRAM_IDS.push(d.id);
}
