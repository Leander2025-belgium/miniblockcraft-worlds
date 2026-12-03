// TERRANOVA 18.0 — procedurele loofbomen voor de realistische laag: een licht gebogen stam, hoofdtakken die
// zich vertakken, en een kruin van bladkaarten aan de uiteinden van de takken (gebogen normalen naar buiten,
// zodat de kruin als één zacht volume belicht wordt). Drie soorten, elk met een eigen vorm en kleur.
// Een aparte, onzichtbare schaduwvorm (bollen per bladtros) zorgt voor een gevlekte schaduw in de schaduwpas.
import { GB, rng } from './geom.js';
import { M } from './pbr.js';

export const SPECIES = [
  { name: 'plataan', trunk: 3.0, crown: [3.9, 3.0], bark: [0.56, 0.52, 0.42], leaf: [0.62, 0.78, 0.42], branches: 6 },
  { name: 'linde', trunk: 2.6, crown: [3.2, 3.6], bark: [0.34, 0.29, 0.24], leaf: [0.48, 0.66, 0.34], branches: 5 },
  { name: 'gleditsia', trunk: 3.3, crown: [3.6, 2.6], bark: [0.30, 0.27, 0.25], leaf: [0.70, 0.80, 0.38], branches: 5 },
];

export function makeTree(sp, seed) {
  const S = SPECIES[sp], R = rng(seed + sp * 101);
  const wood = new GB(), leaves = new GB(), proxy = new GB();
  const bark = [M.BARK, 0.95], leafM = [M.LEAVES, 0.7];
  // stam: licht gebogen, onderaan breder (wortelaanzet)
  const H = S.trunk, trunk = [], tr = [];
  const lean = [(R() - 0.5) * 0.25, (R() - 0.5) * 0.25];
  for (let i = 0; i <= 6; i++) {
    const t = i / 6, y = t * (H + 0.6);
    trunk.push([lean[0] * t * t, y, lean[1] * t * t]);
    tr.push(0.2 * (1 - t * 0.35) + (t < 0.12 ? (0.12 - t) * 1.1 : 0));
  }
  wood.tube(trunk, tr, 10, bark, S.bark);
  const top = trunk[trunk.length - 1];
  const crownC = [top[0], H + S.crown[1] * 0.85, top[2]];
  const tips = [];
  // hoofdtakken met zijtakken
  const nb = S.branches;
  for (let b = 0; b < nb; b++) {
    const a = b / nb * Math.PI * 2 + R() * 0.6, up = 0.55 + R() * 0.35, len = S.crown[0] * (0.75 + R() * 0.3);
    const y0 = H * (0.82 + R() * 0.15), o = [lean[0] * 0.7, y0, lean[1] * 0.7];
    const path = [], rad = [];
    for (let i = 0; i <= 5; i++) {
      const t = i / 5, horiz = len * t, rise = len * t * up * (1.15 - t * 0.35);
      path.push([o[0] + Math.cos(a) * horiz, o[1] + rise, o[2] + Math.sin(a) * horiz]);
      rad.push(0.1 * (1 - t * 0.75));
    }
    wood.tube(path, rad, 6, bark, S.bark);
    for (let k = 1; k < 5; k++) {
      const p = path[k];
      tips.push(p);
      if (k >= 2) { // zijtak
        const a2 = a + (R() - 0.5) * 1.8, l2 = 1.0 + R() * 1.2, e = [p[0] + Math.cos(a2) * l2, p[1] + l2 * (0.3 + R() * 0.5), p[2] + Math.sin(a2) * l2];
        wood.tube([p, [(p[0] + e[0]) / 2, (p[1] + e[1]) / 2 + 0.1, (p[2] + e[2]) / 2], e], [0.045, 0.03, 0.015], 4, bark, S.bark);
        tips.push(e);
      }
    }
    tips.push(path[5]);
  }
  // bladtrossen: aan de takuiteinden plus vulling binnen de kruin (ellipsoïde)
  const [rx, ry] = S.crown;
  for (let i = 0; i < 26; i++) {
    const u = R() * 2 - 1, th = R() * Math.PI * 2, rr = Math.sqrt(1 - u * u), f = 0.55 + R() * 0.45;
    tips.push([crownC[0] + rr * Math.cos(th) * rx * f, crownC[1] + u * ry * f, crownC[2] + rr * Math.sin(th) * rx * f]);
  }
  for (const p of tips) {
    const s = 0.85 + R() * 0.55, tint = 0.82 + R() * 0.3, col = S.leaf.map((v, i) => v * tint * (i === 1 ? 1 : 0.95 + R() * 0.1));
    const dx = p[0] - crownC[0], dy = (p[1] - crownC[1]) * 0.8, dz = p[2] - crownC[2], dl = Math.hypot(dx, dy, dz) || 1;
    const nb0 = [dx / dl * 0.8, dy / dl * 0.8 + 0.45, dz / dl * 0.8], nl = Math.hypot(...nb0), nb2 = nb0.map((v) => v / nl);
    // drie kaarten loodrecht op elkaar, willekeurig gedraaid
    const r1 = R() * Math.PI, r2 = R() * 0.6;
    const ax = [[Math.cos(r1), Math.sin(r2) * 0.3, Math.sin(r1)], [0, 1, 0], [-Math.sin(r1), 0, Math.cos(r1)]];
    leaves.card(p, ax[0].map((v) => v * s), ax[1].map((v) => v * s), nb2, leafM, col);
    leaves.card(p, ax[2].map((v) => v * s), ax[1].map((v) => v * s), nb2, leafM, col);
    leaves.card(p, ax[0].map((v) => v * s), ax[2].map((v) => v * s), nb2, leafM, col);
    // schaduwvorm: kleine achthoek (octaëder) per tros
    const q = s * 0.62, O = [[q, 0, 0], [-q, 0, 0], [0, q, 0], [0, -q, 0], [0, 0, q], [0, 0, -q]].map((d) => proxy.v(p[0] + d[0], p[1] + d[1], p[2] + d[2], 0, 1, 0, 0, 0, leafM, col));
    for (const [a, b, c] of [[0, 2, 4], [2, 1, 4], [1, 3, 4], [3, 0, 4], [2, 0, 5], [1, 2, 5], [3, 1, 5], [0, 3, 5]]) proxy.tri(O[a], O[b], O[c]);
  }
  return { wood, leaves, proxy };
}

// verre versie (± 10 % van de driehoeken): eenvoudige stam en een handvol grote bladkaarten in dezelfde kruinvorm
export function makeTreeLow(sp, seed) {
  const S = SPECIES[sp], R = rng(seed + sp * 101 + 7);
  const wood = new GB(), leaves = new GB();
  const H = S.trunk;
  wood.tube([[0, 0, 0], [0, H * 0.6, 0], [0, H + 1.2, 0]], [0.22, 0.17, 0.1], 5, [M.BARK, 0.95], S.bark);
  const [rx, ry] = S.crown, cy = H + ry * 0.85;
  for (let i = 0; i < 9; i++) {
    const a = i / 9 * Math.PI * 2 + R(), u = (R() - 0.4) * 0.9, rr = Math.sqrt(1 - u * u) * 0.55;
    const p = [Math.cos(a) * rx * rr, cy + u * ry * 0.6, Math.sin(a) * rx * rr];
    const s = Math.max(rx, ry) * 0.62, dl = Math.hypot(p[0], (p[1] - cy) * 0.8, p[2]) || 1;
    const n0 = [p[0] / dl * 0.8, (p[1] - cy) * 0.8 / dl * 0.8 + 0.45, p[2] / dl * 0.8], nl = Math.hypot(...n0), nb = n0.map((v) => v / nl);
    const ca = Math.cos(a), sa = Math.sin(a), tint = 0.85 + R() * 0.25, col = S.leaf.map((v) => v * tint);
    leaves.card(p, [-sa * s, 0, ca * s], [0, s, 0], nb, [M.LEAVES, 0.7], col);
    leaves.card(p, [ca * s, 0, sa * s], [-sa * s * 0.8, s * 0.3, ca * s * 0.8], nb, [M.LEAVES, 0.7], col); // tweede kaart bijna liggend
  }
  return { wood, leaves };
}
