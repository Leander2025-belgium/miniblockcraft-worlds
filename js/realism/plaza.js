// TERRANOVA 18.0 — Megatower Plaza, het eerste volledig realistische referentiegebied van de hybride renderer.
// Voxels blijven de wereld (opslag, botsing, bouwmodus); deze laag legt er realistische oppervlakken en objecten
// op en verbergt in de weergave de voxels die ze vervangt (zie hiddenCells in plaza-data.js).
//   - natuurstenen bestrating (granietplaten met voegen, gepolijst voorplein, kasseiringen rond de fontein)
//   - asfalt en markering van de garage-oprit met betonnen banden
//   - doorlopende betonnen plantenbakken met heesters
//   - ± 250 loofbomen in drie soorten, met boomroosters, wind en gevlekte schaduw
//   - lantaarns met echte lichtplassen 's nachts, banken van graniet en hardhout
//   - een fontein met granieten rand, bewegend water en stralen
import * as THREE from 'three';
import { GB } from './geom.js';
import { M, MAX_LAMPS, makeRealMaterial, leafTexture } from './pbr.js';
import { makeTree, makeTreeLow, SPECIES } from './trees.js';
import { buildPlaza, hiddenCells, S, G, CX, CZ, X0, Z0, N, FOUNTAIN } from './plaza-data.js';

const C = (r, g, b) => [r, g, b];
const WHITE = C(1, 1, 1);

export class RealPlaza {
  constructor(g) {
    this.g = g;
    const t0 = performance.now();
    this.P = buildPlaza();
    this.group = new THREE.Group(); this.group.name = 'realism-plaza';
    const U = g.matOpaque.uniforms;
    this.lampU = { value: Array.from({ length: MAX_LAMPS }, () => new THREE.Vector4()) };
    this.lampNU = { value: 0 };
    this.fountU = { value: new THREE.Vector4(FOUNTAIN.x, G, FOUNTAIN.z, FOUNTAIN.r) };
    const shared = { lampP: this.lampU, lampN: this.lampNU, fountain: this.fountU };
    this.leafTex = leafTexture();
    this.mat = makeRealMaterial(U, shared);
    this.matDecal = makeRealMaterial(U, shared); this.matDecal.polygonOffset = true; this.matDecal.polygonOffsetFactor = -2; this.matDecal.polygonOffsetUnits = -4;
    this.matLeaf = makeRealMaterial(U, { ...shared, leafMap: this.leafTex, side: THREE.DoubleSide });
    this.matJet = makeRealMaterial(U, { ...shared, transparent: true, side: THREE.DoubleSide });
    this.stats = { tris: 0 };
    this.buildGround();
    this.buildPlanters();
    this.buildFurniture();
    this.buildFountain();
    this.buildTrees();
    g.scene.add(this.group);
    this.stats.ms = Math.round(performance.now() - t0);
    this.lampT = 0;
  }

  add(gb, mat, shadow = true, name = '') {
    if (!gb.nv) return null;
    const m = new THREE.Mesh(gb.build(), mat); m.name = name;
    if (shadow) m.layers.enable(1);
    this.group.add(m); this.stats.tris += gb.tris;
    return m;
  }

  // ---- bestrating en oprit: per rij doorlopende stukken van hetzelfde oppervlak samenvoegen ----
  buildGround() {
    const { type } = this.P, gb = new GB(), deco = new GB();
    const MAT = { [S.PAVING]: [M.PAVING, 0.7], [S.ASPHALT]: [M.ASPHALT, 0.9], [S.LINE]: [M.ASPHALT, 0.9], [S.PLANTER]: [M.PAVING, 0.7] };
    const y = G;
    for (let lz = 0; lz < N; lz++) {
      let lx = 0;
      while (lx < N) {
        const ed = this.P.edited, t0 = ed[lz * N + lx] ? S.NONE : type[lz * N + lx], k = t0 === S.LINE ? S.ASPHALT : t0;
        if (!MAT[k]) { lx++; continue; }
        let e = lx + 1;
        while (e < N) { const t = type[lz * N + e]; if (ed[lz * N + e] || (t === S.LINE ? S.ASPHALT : t) !== k) break; e++; }
        const x0 = X0 + lx, x1 = X0 + e, z0 = Z0 + lz, z1 = z0 + 1;
        gb.poly([[x0, y, z0], [x1, y, z0], [x1, y, z1], [x0, y, z1]], [0, 1, 0], MAT[k], WHITE);
        lx = e;
      }
    }
    // markering op de oprit (wit, onderbroken) en betonnen banden aan beide kanten
    for (let x = CX + 48; x < 42 * 128 - 14; x++) {
      if (x % 6 < 3 && type[(CZ + 15 - Z0) * N + (x - X0)] === S.LINE) deco.poly([[x, y, CZ + 15.4], [x + 1, y, CZ + 15.4], [x + 1, y, CZ + 15.6], [x, y, CZ + 15.6]], [0, 1, 0], [M.PLAIN, 0.6], C(0.86, 0.86, 0.84));
    }
    const rx0 = CX + 48, rx1 = 42 * 128 - 14;
    gb.box(rx0, y, CZ + 11.85, rx1, y + 0.13, CZ + 12.1, [M.CURB, 0.85], C(0.74, 0.73, 0.70), 0.03);
    gb.box(rx0, y, CZ + 18.9, rx1, y + 0.13, CZ + 19.15, [M.CURB, 0.85], C(0.74, 0.73, 0.70), 0.03);
    // boomroosters (gietijzer) rond elke boom
    for (const t of this.P.trees) {
      const r = 1.2, s = deco.nv;
      deco.poly([[t.x - r, y, t.z - r], [t.x + r, y, t.z - r], [t.x + r, y, t.z + r], [t.x - r, y, t.z + r]], [0, 1, 0], [M.GRATE, 0.55], C(0.20, 0.19, 0.18));
      // lokale coördinaten voor het sleuvenpatroon zitten in de positie: de shader gebruikt vObj, hier = wereld;
      // daarom het rooster als object-ruimte via uv: we zetten uv op (-1..1) en laten de shader die lezen
      for (let i = 0; i < 4; i++) { deco.uv[(s + i) * 2] = [-1, 1, 1, -1][i]; deco.uv[(s + i) * 2 + 1] = [-1, -1, 1, 1][i]; }
    }
    this.groundMeshes = [];
    const pave = this.add(gb, this.mat, false, 'bestrating'); this.groundMeshes.push(pave); if (pave) pave.renderOrder = -1; // eerst tekenen: de verborgen ondergrond eronder valt dan weg door de dieptetest
    this.groundMeshes.push(this.add(deco, this.matDecal, false, 'markering'));
  }
  // TERRANOVA 19.0 — bouwmodus: na een bewerking op het plein (hiddenCells zet P.edited/P.dirty) de bestrating
  // zonder de bewerkte vakken opnieuw opbouwen en bomen op bewerkte vakken weghalen; de voxels zijn daar weer zichtbaar
  refreshEdits() {
    this.P.dirty = false;
    for (const m of this.groundMeshes || []) if (m) { m.geometry.dispose(); m.removeFromParent(); }
    this.buildGround();
    const ed = this.P.edited, before = this.P.trees.length;
    this.P.trees = this.P.trees.filter((t) => !ed[(Math.floor(t.z) - Z0) * N + (Math.floor(t.x) - X0)]);
    if (this.P.trees.length !== before) for (const S of this.treeSets) S.list = S.list.filter((t) => this.P.trees.includes(t));
    this.treeLod = null;
  }

  // ---- plantenbakken: afgeschuind beton, aarde, heesters (bolvormige struiken) ----
  buildPlanters() {
    const gb = new GB(), bush = new GB();
    const conc = [M.CONCRETE, 0.85], cc = C(0.70, 0.69, 0.66);
    let seed = 1;
    const R = () => ((seed = (seed * 16807) % 2147483647) / 2147483647);
    for (const p of this.P.planters) {
      const h = 0.78, w = 0.18;
      gb.box(p.x0, G, p.z0, p.x1, G + h, p.z1, conc, cc, 0.04);
      // aarde iets lager dan de rand (binnenrand als lip): bovenvlak van aarde
      gb.poly([[p.x0 + w, G + h + 0.002, p.z0 + w], [p.x1 - w, G + h + 0.002, p.z0 + w], [p.x1 - w, G + h + 0.002, p.z1 - w], [p.x0 + w, G + h + 0.002, p.z1 - w]], [0, 1, 0], [M.SOIL, 0.98], WHITE);
      // heesters: rij afgeplatte bollen langs de bak
      const len = Math.max(p.x1 - p.x0, p.z1 - p.z0), along = p.x1 - p.x0 > p.z1 - p.z0;
      for (let s = 0.7; s < len - 0.5; s += 0.9 + R() * 0.5) {
        const x = along ? p.x0 + s : (p.x0 + p.x1) / 2 + (R() - 0.5) * 0.5, z = along ? (p.z0 + p.z1) / 2 + (R() - 0.5) * 0.5 : p.z0 + s;
        const r = 0.45 + R() * 0.3, tint = 0.8 + R() * 0.35;
        const col = R() < 0.12 ? C(0.75 * tint, 0.42 * tint, 0.55 * tint) : C(0.34 * tint, 0.5 * tint, 0.26 * tint); // af en toe een bloeiende struik
        const prof = []; for (let i = 0; i <= 5; i++) { const a = -0.25 + i / 5 * (Math.PI / 2 + 0.25); prof.push([Math.cos(a) * r * (1 + (R() - 0.5) * 0.15), Math.sin(a) * r * 0.85]); }
        prof[prof.length - 1][0] = 0.001;
        bush.lathe(x, G + h - 0.02, z, prof, 9, [M.BUSH, 0.7], col);
      }
    }
    this.add(gb, this.mat, true, 'plantenbakken');
    this.add(bush, this.mat, true, 'heesters');
  }

  // ---- straatmeubilair: lantaarns en banken ----
  buildFurniture() {
    const gb = new GB(), lampGlow = new GB();
    const metal = [M.METAL, 0.42], dark = C(0.17, 0.18, 0.19);
    for (const l of this.P.lamps) {
      // voet (graniet), mast (taps), arm naar het plein, platte led-kop
      gb.lathe(l.x, G, l.z, [[0.2, 0], [0.2, 0.35], [0.14, 0.42], [0.001, 0.42]], 12, [M.POLISHED, 0.2], C(0.22, 0.22, 0.23));
      gb.lathe(l.x, G + 0.42, l.z, [[0.085, 0], [0.07, 2.5], [0.055, 5.2], [0.001, 5.25]], 10, metal, dark);
      const ca = Math.cos(l.yaw), sa = Math.sin(l.yaw);
      gb.tube([[l.x, G + 5.4, l.z], [l.x + ca * 0.6, G + 5.62, l.z + sa * 0.6], [l.x + ca * 1.1, G + 5.6, l.z + sa * 1.1]], [0.045, 0.04, 0.04], 6, metal, dark);
      const hx = l.x + ca * 1.35, hz = l.z + sa * 1.35;
      gb.box(hx - 0.34, G + 5.48, hz - 0.2, hx + 0.34, G + 5.66, hz + 0.2, metal, dark, 0.03, false);
      lampGlow.poly([[hx - 0.3, G + 5.475, hz - 0.16], [hx + 0.3, G + 5.475, hz - 0.16], [hx + 0.3, G + 5.475, hz + 0.16], [hx - 0.3, G + 5.475, hz + 0.16]], [0, -1, 0], [M.LAMP, 0.4], C(1.0, 0.9, 0.72));
      l.light = [hx, G + 5.3, hz];
    }
    for (const b of this.P.benches) {
      // twee granieten blokken als poten, zitting van vijf hardhouten latten, rugleuning van drie latten
      const ca = Math.cos(b.yaw), sa = Math.sin(b.yaw);
      const P = (u, w) => [b.x + ca * u - sa * w, b.z + sa * u + ca * w]; // u langs de bank, w naar achter
      const block = (u0, u1, w0, w1, y0, y1, mat, col, bev) => {
        const pts = [P(u0, w0), P(u1, w0), P(u1, w1), P(u0, w1)];
        const xs = pts.map((p) => p[0]), zs = pts.map((p) => p[1]);
        if (Math.abs(sa) < 0.01 || Math.abs(ca) < 0.01) gb.box(Math.min(...xs), y0, Math.min(...zs), Math.max(...xs), y1, Math.max(...zs), mat, col, bev);
        else { // schuin (rond de fontein): gedraaid blok
          const tb = new GB(); tb.box(u0, y0, w0, u1, y1, w1, mat, col, bev);
          for (let i = 0; i < tb.nv; i++) {
            const u = tb.p[i * 3], w = tb.p[i * 3 + 2], nu = tb.n[i * 3], nw = tb.n[i * 3 + 2];
            gb.v(b.x + ca * u - sa * w, tb.p[i * 3 + 1], b.z + sa * u + ca * w, ca * nu - sa * nw, tb.n[i * 3 + 1], sa * nu + ca * nw, tb.uv[i * 2], tb.uv[i * 2 + 1], [tb.m[i * 2], tb.m[i * 2 + 1]], [tb.c[i * 3], tb.c[i * 3 + 1], tb.c[i * 3 + 2]]);
          }
          const base = gb.nv - tb.nv; for (const i of tb.idx) gb.idx.push(base + i);
        }
      };
      const stone = [M.POLISHED, 0.35], sc = C(0.46, 0.45, 0.43), wood = [M.WOOD, 0.6], wc = C(0.55, 0.36, 0.22);
      block(-0.95, -0.65, -0.25, 0.22, G, G + 0.42, stone, sc, 0.025);
      block(0.65, 0.95, -0.25, 0.22, G, G + 0.42, stone, sc, 0.025);
      for (let k = 0; k < 5; k++) block(-1.05, 1.05, -0.24 + k * 0.095, -0.24 + k * 0.095 + 0.08, G + 0.42, G + 0.47, wood, wc, 0.012);
      for (let k = 0; k < 3; k++) block(-1.05, 1.05, 0.2, 0.24, G + 0.55 + k * 0.12, G + 0.64 + k * 0.12, wood, wc, 0.012);
      block(-0.9, -0.86, 0.19, 0.25, G + 0.42, G + 0.9, [M.METAL, 0.4], dark, 0.005);
      block(0.86, 0.9, 0.19, 0.25, G + 0.42, G + 0.9, [M.METAL, 0.4], dark, 0.005);
    }
    this.add(gb, this.mat, true, 'meubilair');
    this.add(lampGlow, this.mat, false, 'lampen');
  }

  // ---- fontein: granieten rand, bassin, getrapte schalen, waterstralen ----
  buildFountain() {
    const gb = new GB(), water = new GB(), jets = new GB();
    const { x, z, r } = FOUNTAIN, gran = [M.POLISHED, 0.22], gc = C(0.26, 0.26, 0.27);
    // rand: binnenwand van de bodem tot boven, brede afgeronde bovenrand, buitenkant tot de bestrating
    gb.lathe(x, G, z, [[r - 0.4, -1.6], [r - 0.4, 0.38], [r - 0.32, 0.47], [r - 0.15, 0.5], [r + 0.45, 0.5], [r + 0.62, 0.44], [r + 0.65, 0.3], [r + 0.65, 0.0]].reverse(), 72, gran, gc);
    // bodem van het bassin (donkerblauw-grijs)
    gb.lathe(x, G - 1.6, z, [[r - 0.4, 0], [0.001, 0]], 48, [M.CONCRETE, 0.8], C(0.20, 0.27, 0.30));
    // middenstuk: sokkel, onderste schaal, zuil, bovenste schaal
    gb.lathe(x, G - 1.6, z, [[1.3, 0], [1.3, 1.9], [0.9, 2.1], [0.55, 2.3], [0.4, 2.6], [0.001, 2.6]], 32, gran, gc);
    gb.lathe(x, G + 0.9, z, [[0.35, 0], [1.6, 0.35], [2.7, 0.62], [2.8, 0.75], [2.62, 0.78], [1.5, 0.6], [0.3, 0.55]], 48, gran, C(0.32, 0.32, 0.33));
    gb.lathe(x, G + 1.45, z, [[0.26, 0], [0.2, 1.2], [0.24, 1.4]], 16, gran, gc);
    gb.lathe(x, G + 2.85, z, [[0.2, 0], [0.9, 0.22], [1.35, 0.4], [1.4, 0.48], [1.26, 0.5], [0.6, 0.38], [0.15, 0.34]], 36, gran, C(0.32, 0.32, 0.33));
    // wateroppervlak in het bassin en in de onderste schaal
    water.lathe(x, G - 0.12, z, [[r - 0.4, 0], [0.001, 0]], 64, [M.WATER, 0.03], WHITE);
    water.lathe(x, G + 1.6, z, [[2.62, 0], [0.3, 0]], 36, [M.WATER, 0.03], WHITE);
    // stralen: één hoge in het midden, een krans van boogstralen van de rand naar binnen
    jets.lathe(x, G + 3.2, z, [[0.16, 0], [0.12, 1.2], [0.07, 2.4], [0.001, 2.9]], 12, [M.JET, 0.05], WHITE);
    for (let k = 0; k < 16; k++) {
      const a = k / 16 * Math.PI * 2, ca = Math.cos(a), sa = Math.sin(a), path = [], rad = [];
      for (let i = 0; i <= 10; i++) { const t = i / 10, rr = (r - 0.6) - t * 4.8; path.push([x + ca * rr, G + 0.45 + Math.sin(t * Math.PI) * 2.1 - t * 0.55, z + sa * rr]); rad.push(0.05 + t * 0.03); }
      jets.tube(path, rad, 6, [M.JET, 0.05], WHITE);
    }
    // overloop van de bovenste schaal: dunne waterrok
    jets.lathe(x, G + 1.62, z, [[1.36, 1.68], [1.45, 1.1], [1.55, 0.4], [1.6, 0.02]], 36, [M.JET, 0.05], WHITE);
    this.add(gb, this.mat, true, 'fontein');
    this.add(water, this.mat, false, 'fonteinwater');
    const j = this.add(jets, this.matJet, false, 'stralen'); if (j) j.renderOrder = 2;
  }

  // ---- bomen: per soort een detailmodel (dichtbij, met schaduwvorm) en een licht model (veraf), geïnstantieerd;
  // update() verdeelt de bomen elke halve seconde over beide volgens de afstand tot de camera ----
  buildTrees() {
    this.treeSets = [];
    for (let sp = 0; sp < SPECIES.length; sp++) {
      const list = this.P.trees.filter((t) => t.v === sp);
      if (!list.length) continue;
      const T = makeTree(sp, 17 + sp), L = makeTreeLow(sp, 17 + sp);
      const mk = (gb, mat, layers) => {
        const im = new THREE.InstancedMesh(gb.build(), mat, list.length);
        im.count = 0; im.frustumCulled = false;
        if (layers === 'both') im.layers.enable(1); else if (layers === 'shadow') im.layers.set(1);
        this.group.add(im); im.userData.tris = gb.tris;
        return im;
      };
      this.treeSets.push({ list, near: [mk(T.wood, this.mat, 'both'), mk(T.leaves, this.matLeaf, 'none'), mk(T.proxy, this.mat, 'shadow')], far: [mk(L.wood, this.mat, 'none'), mk(L.leaves, this.matLeaf, 'none')] });
      this.stats.tris += (T.wood.tris + T.leaves.tris) * list.length; // bovengrens (alles dichtbij)
    }
    this.m4 = new THREE.Matrix4(); this.q = new THREE.Quaternion(); this.v = new THREE.Vector3(); this.sc = new THREE.Vector3(); this.up = new THREE.Vector3(0, 1, 0);
    this.treeT = 0;
  }
  sortTrees(cx, cz) {
    const NEAR2 = 100 * 100; // detailbomen tot 100 m, daarna het lichte model
    let near = 0, far = 0;
    for (const S of this.treeSets) {
      let a = 0, b = 0;
      for (const t of S.list) {
        this.q.setFromAxisAngle(this.up, t.rot); this.v.set(t.x, G, t.z); this.sc.setScalar(t.s); this.m4.compose(this.v, this.q, this.sc);
        if ((t.x - cx) ** 2 + (t.z - cz) ** 2 < NEAR2) { for (const m of S.near) m.setMatrixAt(a, this.m4); a++; } else { for (const m of S.far) m.setMatrixAt(b, this.m4); b++; }
      }
      for (const m of S.near) { m.count = a; m.instanceMatrix.needsUpdate = true; }
      for (const m of S.far) { m.count = b; m.instanceMatrix.needsUpdate = true; }
      near += a; far += b;
    }
    this.treeLod = { near, far };
  }

  // voxels die deze laag vervangt (voor game.js: alleen tijdens het meshen op 0)
  hidden(src, x0, z0, x1, z1) { return hiddenCells(this.P, src, x0, z0, x1, z1); }
  solid(x, y, z) { return this.P.solid.has(this.P.key(x, y, z)); }

  update(dt) {
    if (this.P.dirty) this.refreshEdits();
    const cam = this.g.camera.position;
    const d = Math.max(Math.abs(cam.x - CX), Math.abs(cam.z - CZ));
    // buiten zicht (ver weg of diep ondergronds): niet tekenen
    this.group.visible = d < 260 + (this.g.settings.lod || 600) && !(this.g.isUnderground && cam.y < G - 6);
    if (!this.group.visible) return;
    this.treeT -= dt;
    if (this.treeT <= 0 || !this.treeLod) { this.treeT = 0.5; this.sortTrees(cam.x, cam.z); }
    // de dichtstbijzijnde lantaarns naar de shader (elke 0,4 s)
    this.lampT -= dt;
    if (this.lampT > 0) return;
    this.lampT = 0.4;
    const L = this.P.lamps.map((l) => [l, (l.light[0] - cam.x) ** 2 + (l.light[2] - cam.z) ** 2]).sort((a, b) => a[1] - b[1]).slice(0, MAX_LAMPS);
    L.forEach(([l], i) => this.lampU.value[i].set(l.light[0], l.light[1], l.light[2], 1));
    this.lampNU.value = L.length;
  }

  dispose() {
    this.group.traverse((o) => { if (o.geometry) o.geometry.dispose(); });
    for (const m of [this.mat, this.matDecal, this.matLeaf, this.matJet]) m.dispose();
    this.leafTex.dispose();
    this.group.removeFromParent();
  }
}
