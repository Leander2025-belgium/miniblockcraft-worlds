// TERRANOVA 18.0 — procedurele geometrie voor de realistische laag: afgeschuinde blokken, draaiprofielen (lathe),
// buizen langs een pad (stammen, takken, waterstralen) en kaarten (bladeren). Elk hoekpunt krijgt positie, normaal,
// uv, materiaal (aM = id, ruwheid) en kleur (aCol); zie js/realism/pbr.js.
import * as THREE from 'three';

export class GB {
  constructor() { this.p = []; this.n = []; this.uv = []; this.m = []; this.c = []; this.idx = []; this.nv = 0; }
  v(x, y, z, nx, ny, nz, u, w, mat, col) {
    this.p.push(x, y, z); this.n.push(nx, ny, nz); this.uv.push(u, w); this.m.push(mat[0], mat[1]); this.c.push(col[0], col[1], col[2]);
    return this.nv++;
  }
  tri(a, b, c) { this.idx.push(a, b, c); }
  quad(a, b, c, d) { this.idx.push(a, b, c, a, c, d); }
  // veelhoek (bol, in volgorde) met één normaal; de draairichting wordt naar de normaal gezet
  poly(pts, nrm, mat, col, uvs) {
    const [a, b, c] = pts, e1 = [b[0] - a[0], b[1] - a[1], b[2] - a[2]], e2 = [c[0] - a[0], c[1] - a[1], c[2] - a[2]];
    const cr = [e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]];
    const flip = cr[0] * nrm[0] + cr[1] * nrm[1] + cr[2] * nrm[2] < 0;
    const ids = pts.map((q, i) => this.v(q[0], q[1], q[2], nrm[0], nrm[1], nrm[2], uvs ? uvs[i][0] : q[0] + q[2], uvs ? uvs[i][1] : q[1], mat, col));
    for (let i = 1; i < ids.length - 1; i++) flip ? this.tri(ids[0], ids[i + 1], ids[i]) : this.tri(ids[0], ids[i], ids[i + 1]);
  }
  // afgeschuind blok (rand b): 6 vlakken, 12 schuine randen, 8 hoekdriehoekjes — vangt licht op de randen zoals echte steen
  box(x0, y0, z0, x1, y1, z1, mat, col, b = 0.03, skipBottom = true) {
    const c = [(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2], h = [(x1 - x0) / 2, (y1 - y0) / 2, (z1 - z0) / 2];
    b = Math.min(b, h[0] * 0.45, h[1] * 0.45, h[2] * 0.45);
    // punt op vlak `ax` bij hoek s = [sx, sy, sz]
    const P = (s, ax) => [0, 1, 2].map((k) => c[k] + s[k] * (k === ax ? h[k] : h[k] - b));
    const S = [-1, 1];
    for (let ax = 0; ax < 3; ax++) for (const sa of S) {
      if (skipBottom && ax === 1 && sa < 0) continue;
      const o1 = (ax + 1) % 3, o2 = (ax + 2) % 3, pts = [];
      for (const [u, w] of [[-1, -1], [1, -1], [1, 1], [-1, 1]]) { const s = [0, 0, 0]; s[ax] = sa; s[o1] = u; s[o2] = w; pts.push(P(s, ax)); }
      const nrm = [0, 0, 0]; nrm[ax] = sa; this.poly(pts, nrm, mat, col);
    }
    if (b <= 0) return;
    for (let a1 = 0; a1 < 3; a1++) for (let a2 = a1 + 1; a2 < 3; a2++) for (const s1 of S) for (const s2 of S) {
      if (skipBottom && ((a1 === 1 && s1 < 0) || (a2 === 1 && s2 < 0))) continue;
      const a3 = 3 - a1 - a2, pts = [];
      for (const [s3, ax] of [[-1, a1], [-1, a2], [1, a2], [1, a1]]) { const s = [0, 0, 0]; s[a1] = s1; s[a2] = s2; s[a3] = s3; pts.push(P(s, ax)); }
      const nrm = [0, 0, 0]; nrm[a1] = s1 * 0.7071; nrm[a2] = s2 * 0.7071; this.poly(pts, nrm, mat, col);
    }
    for (const sx of S) for (const sy of S) for (const sz of S) {
      if (skipBottom && sy < 0) continue;
      const s = [sx, sy, sz]; this.poly([P(s, 0), P(s, 1), P(s, 2)], [sx * 0.577, sy * 0.577, sz * 0.577], mat, col);
    }
  }
  // draaiprofiel rond de y-as: prof = [[r, y], ...] van onder naar boven; gladde normalen
  lathe(cx, cy, cz, prof, seg, mat, col, a0 = 0, a1 = Math.PI * 2) {
    const full = Math.abs(a1 - a0 - Math.PI * 2) < 1e-6, nA = full ? seg : seg + 1, rows = [];
    for (let i = 0; i < prof.length; i++) {
      const [r, y] = prof[i], pr = prof[Math.max(0, i - 1)], nx = prof[Math.min(prof.length - 1, i + 1)];
      const dr = nx[0] - pr[0], dy = nx[1] - pr[1], l = Math.hypot(dr, dy) || 1, nr = dy / l, ny = -dr / l;
      const row = [];
      for (let k = 0; k < nA; k++) {
        const a = a0 + (a1 - a0) * k / seg, ca = Math.cos(a), sa = Math.sin(a);
        row.push(this.v(cx + r * ca, cy + y, cz + r * sa, nr * ca, ny, nr * sa, k / seg, i / (prof.length - 1), mat, col));
      }
      rows.push(row);
    }
    for (let i = 0; i < rows.length - 1; i++) for (let k = 0; k < seg; k++) {
      const k2 = full ? (k + 1) % seg : k + 1;
      this.quad(rows[i][k], rows[i + 1][k], rows[i + 1][k2], rows[i][k2]); // tegen de klok in, gezien vanaf de normaal
    }
  }
  // buis langs een pad (punten [x, y, z] met straal r per punt), ronde doorsnede; uv: x rond, y langs
  tube(path, radii, seg, mat, col, cap = false) {
    const rows = [];
    let prevN = null;
    for (let i = 0; i < path.length; i++) {
      const a = path[Math.max(0, i - 1)], b = path[Math.min(path.length - 1, i + 1)];
      const t = new THREE.Vector3(b[0] - a[0], b[1] - a[1], b[2] - a[2]).normalize();
      let nn = prevN ? prevN.clone().sub(t.clone().multiplyScalar(prevN.dot(t))) : new THREE.Vector3(Math.abs(t.y) < 0.9 ? 0 : 1, Math.abs(t.y) < 0.9 ? 1 : 0, 0).cross(t);
      if (nn.lengthSq() < 1e-8) nn = new THREE.Vector3(1, 0, 0).cross(t);
      nn.normalize(); prevN = nn;
      const bn = t.clone().cross(nn), row = [];
      for (let k = 0; k <= seg; k++) {
        const ang = k / seg * Math.PI * 2, ca = Math.cos(ang), sa = Math.sin(ang);
        const dx = nn.x * ca + bn.x * sa, dy = nn.y * ca + bn.y * sa, dz = nn.z * ca + bn.z * sa, r = radii[i];
        row.push(this.v(path[i][0] + dx * r, path[i][1] + dy * r, path[i][2] + dz * r, dx, dy, dz, k / seg, i / (path.length - 1) * 2, mat, col));
      }
      rows.push(row);
    }
    for (let i = 0; i < rows.length - 1; i++) for (let k = 0; k < seg; k++) this.quad(rows[i][k], rows[i][k + 1], rows[i + 1][k + 1], rows[i + 1][k]);
    if (cap) { const e = path[path.length - 1], last = rows[rows.length - 1], ci = this.v(e[0], e[1], e[2], 0, 1, 0, 0.5, 1, mat, col); for (let k = 0; k < seg; k++) this.tri(last[k], ci, last[k + 1]); }
  }
  // rechthoekige kaart (bladeren): midden m, twee assen u en w (halve maten), gebogen normaal nb
  card(m, u, w, nb, mat, col) {
    const ids = [[-1, -1, 0, 0], [1, -1, 1, 0], [1, 1, 1, 1], [-1, 1, 0, 1]].map(([a, b, s, t]) => this.v(m[0] + u[0] * a + w[0] * b, m[1] + u[1] * a + w[1] * b, m[2] + u[2] * a + w[2] * b, nb[0], nb[1], nb[2], s, t, mat, col));
    this.quad(ids[0], ids[1], ids[2], ids[3]);
  }
  build() {
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.Float32BufferAttribute(this.p, 3));
    g.setAttribute('normal', new THREE.Float32BufferAttribute(this.n, 3));
    g.setAttribute('uv', new THREE.Float32BufferAttribute(this.uv, 2));
    g.setAttribute('aM', new THREE.Float32BufferAttribute(this.m, 2));
    g.setAttribute('aCol', new THREE.Float32BufferAttribute(this.c, 3));
    g.setIndex(this.nv > 65535 ? new THREE.Uint32BufferAttribute(this.idx, 1) : new THREE.Uint16BufferAttribute(this.idx, 1));
    g.computeBoundingSphere();
    return g;
  }
  get tris() { return this.idx.length / 3; }
}

// eenvoudige pseudo-random reeks (vaste uitkomst per zaadje)
export function rng(seed) { let s = (seed * 2654435761) >>> 0 || 1; return () => ((s = (s * 1664525 + 1013904223) >>> 0) / 4294967296); }
