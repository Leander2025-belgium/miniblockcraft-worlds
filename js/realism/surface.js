// TERRANOVA 19.0 — herbruikbare realistische laag voor elke voxelwereld (eerst Greenisland: Grand Shopping Boulevard
// en het stationsplein van Munkbay Central).
//
// Anders dan Megatower Plaza (js/realism/plaza.js, vaste indeling uit de generator) wordt deze laag per chunk
// afgeleid van de voxels zoals ze NU zijn, op het moment dat de chunk gemesht wordt (game.js buildChunk):
//   - de bovenste blok van een kolom (met lucht erboven) in een van de gebieden wordt vervangen door echte
//     geometrie: stoeptegels, kasseien, asfalt (met fijne steenslag), rood fietspad, witte markering;
//   - voxelbomen (stam + bladeren) worden vervangen door procedurele loofbomen (js/realism/trees.js);
//   - wat de speler in de bouwmodus wegneemt of neerzet, verandert de voxels → de chunk wordt opnieuw gemesht →
//     deze laag volgt vanzelf (geen 'spookbestrating' meer zoals vroeger op het plein).
// De wereldgegevens, opslag en botsing veranderen nooit: verborgen voxels worden alleen tijdens het meshen op 0 gezet.
import * as THREE from 'three';
import { GB } from './geom.js';
import { B } from '../blocks.js';
import { M, makeRealMaterial, leafTexture, MAX_LAMPS } from './pbr.js';
import { makeTree, makeTreeLow, SPECIES } from './trees.js';

const C = (r, g, b) => [r, g, b];
// blok → [materiaal, ruwheid, kleur]; alles wat hier niet staat blijft een voxel
export const SURF = {
  [B.SIDEWALK]: [M.SLAB, 0.8, C(0.72, 0.70, 0.66)],
  [B.COBBLE]: [M.SETT, 0.7, C(0.50, 0.48, 0.45)],
  [B.ASPHALT]: [M.ASPHALT, 0.9, C(1, 1, 1)],
  [B.LINE_WHITE]: [M.ASPHALT, 0.9, C(1, 1, 1)],
  [B.BIKE_PATH]: [M.CONCRETE, 0.85, C(0.55, 0.22, 0.18)],
  [B.BUS_LANE]: [M.CONCRETE, 0.85, C(0.42, 0.22, 0.20)],
};
const LIFT = 0.015; // tegels net boven de voxels (geen z-gevecht)
const LOGS = new Set([B.LOG, B.BIRCH_LOG].filter((b) => b != null));
const LEAVES = new Set([B.LEAVES, B.BIRCH_LEAVES, B.PINE_LEAVES].filter((b) => b != null));

// pure functie (ook in node te testen): welke voxels van een chunk vervangen worden en wat er komt.
// w = { vox, H, size, y0 }, ox/oz = wereldpositie van de tegel, [x0,x1)×[z0,z1) lokaal; inRegion(wx, wz);
// solidAt(wx, y, wz) = is er een blok buiten de tegel (of null)
export function scanChunk(w, ox, oz, x0, z0, x1, z1, inRegion, solidAt) {
  const { vox, H, size } = w, y0 = w.y0 || 0;
  // hoogste vaste blok van een buurkolom op of onder hoogte `ref` (luifels en balkons erboven tellen niet)
  const colTop = (x, z, ref) => {
    if (x >= 0 && z >= 0 && x < size && z < size) { const b = (z * size + x) * H; for (let y = Math.min(H - 1, ref - y0); y >= 0; y--) if (vox[b + y]) return y + y0; return y0 - 1; }
    return solidAt ? (solidAt(ox + x, ref, oz + z) ? ref : solidAt(ox + x, ref - 1, oz + z) ? ref - 1 : ref - 2) : null;
  };
  const cells = [], hid = [], trees = [], lamps = [];
  for (let z = z0; z < z1; z++) for (let x = x0; x < x1; x++) {
    const wx = ox + x, wz = oz + z;
    if (!inRegion(wx, wz)) continue;
    const base = (z * size + x) * H;
    let top = -1; for (let y = H - 1; y >= 0; y--) if (vox[base + y]) { top = y; break; }
    if (top < 0) continue;
    // 19.0: straatlantaarn (LAMP-blok bovenaan een paal) → lichtplas op de straat bij nacht
    if (vox[base + top] === B.LAMP) lamps.push({ x: wx + 0.5, y: top + y0 + 0.4, z: wz + 0.5 });
    // voxelboom: stam op een vaste ondergrond → één echte boom, stam en bladeren in een straal van 4 verbergen
    let ly = -1;
    for (let y = 1; y <= top; y++) if (LOGS.has(vox[base + y]) && !LOGS.has(vox[base + y - 1]) && vox[base + y - 1] && !LEAVES.has(vox[base + y - 1])) { ly = y; break; }
    if (ly >= 0) {
      trees.push({ x: wx + 0.5, y: ly + y0, z: wz + 0.5 });
      for (let dz = -4; dz <= 4; dz++) for (let dx = -4; dx <= 4; dx++) {
        if (dx * dx + dz * dz > 18) continue;
        const xx = x + dx, zz = z + dz;
        if (xx < 0 || zz < 0 || xx >= size || zz >= size) continue;
        const bb = (zz * size + xx) * H;
        for (let y = ly; y < Math.min(H, ly + 16); y++) { const v = vox[bb + y]; if (LOGS.has(v) || LEAVES.has(v)) hid.push(bb + y); }
      }
      top = ly; // de ondergrond onder de stam blijft een gewoon oppervlak
    }
    // het loopoppervlak: het hoogste vervangbare blok met lucht erboven (onder luifels en balkons door)
    let b = 0, sy = -1;
    // (hoogstens 2 vaste blokken erboven mogen: een luifel of balkon; meer = binnen in een gebouw → overslaan)
    let solidAbove = 0;
    for (let y = top; y >= Math.max(0, top - 14); y--) {
      const v = vox[base + y];
      if (SURF[v] && (y + 1 >= H || !vox[base + y + 1] || (ly >= 0 && y + 1 === ly))) { b = v; sy = y; break; }
      if (v && !LEAVES.has(v) && !LOGS.has(v) && ++solidAbove > 2) break;
    }
    if (sy < 0) continue;
    top = sy;
    const s = SURF[b];
    if (!s) continue;
    // het voxeloppervlak zelf blijft staan (1,5 cm onder de tegel): zo schijnt het verre LOD-terrein er tijdens het
    // laden nooit doorheen en blijft botsing/opslag ongewijzigd; alleen voxelbomen worden verborgen
    const y = top + y0;
    // zijkanten alleen waar de buur lager ligt (anders ligt die zijkant verborgen onder de tegel)
    const sides = [];
    for (const [dx, dz] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) { const t = colTop(x + dx, z + dz, y); if (t != null && t < y) sides.push([dx, dz, Math.max(t + 1, y - 1)]); }
    cells.push({ x: wx, z: wz, y, b, sides, line: b === B.LINE_WHITE });
  }
  return { cells, hid, trees, lamps };
}

export class RealSurface {
  // regions: [{ name, x0, z0, x1, z1 }] in wereldcoördinaten
  constructor(g, regions) {
    this.g = g; this.regions = regions;
    const U = g.matOpaque.uniforms;
    this.leafTex = leafTexture();
    // 19.0: lantaarns uit de voxels (de dichtstbijzijnde MAX_LAMPS) verlichten de straat bij nacht
    this.lampU = { value: Array.from({ length: MAX_LAMPS }, () => new THREE.Vector4()) }; this.lampNU = { value: 0 };
    const sh = { lampP: this.lampU, lampN: this.lampNU };
    this.mat = makeRealMaterial(U, sh);
    this.matDecal = makeRealMaterial(U, sh); this.matDecal.polygonOffset = true; this.matDecal.polygonOffsetFactor = -2; this.matDecal.polygonOffsetUnits = -4;
    this.matLeaf = makeRealMaterial(U, { ...sh, leafMap: this.leafTex, side: THREE.DoubleSide });
    this.matSurf = makeRealMaterial(U, sh); this.matSurf.polygonOffset = true; this.matSurf.polygonOffsetFactor = -1; this.matSurf.polygonOffsetUnits = -2;
    this.group = new THREE.Group(); this.group.name = 'realism-surface'; g.scene.add(this.group);
    this.chunkLamps = new Map(); // chunk-mesh → lantaarns
    this.chunkTrees = new Map(); // chunk-mesh → bomen; weg zodra de chunk uit de scène is
    this.treesDirty = true; this.treeT = 0; this.stats = { chunks: 0, cells: 0, trees: 0 };
    this.models = SPECIES.map((_, sp) => ({ hi: makeTree(sp, 17 + sp), lo: makeTreeLow(sp, 17 + sp) }));
    this.m4 = new THREE.Matrix4(); this.q = new THREE.Quaternion(); this.v = new THREE.Vector3(); this.sc = new THREE.Vector3(); this.up = new THREE.Vector3(0, 1, 0);
  }
  bounds() { let x0 = 1e9, z0 = 1e9, x1 = -1e9, z1 = -1e9; for (const r of this.regions) { x0 = Math.min(x0, r.x0); z0 = Math.min(z0, r.z0); x1 = Math.max(x1, r.x1); z1 = Math.max(z1, r.z1); } return { x0, z0, x1, z1 }; }
  inRegion(x, z) { for (const r of this.regions) if (x >= r.x0 && x < r.x1 && z >= r.z0 && z < r.z1) return true; return false; }
  touches(src, x0, z0, x1, z1) {
    const ax0 = src.ox + x0 - 5, az0 = src.oz + z0 - 5, ax1 = src.ox + x1 + 5, az1 = src.oz + z1 + 5;
    return this.regions.some((r) => r.x0 < ax1 && r.x1 > ax0 && r.z0 < az1 && r.z1 > az0);
  }

  // voor game.js buildChunk: { hid, mesh } of null
  chunk(src, x0, z0, x1, z1) {
    if (!this.touches(src, x0, z0, x1, z1)) return null;
    const W = this.g.world;
    const r = scanChunk(src.w, src.ox, src.oz, x0, z0, x1, z1, (x, z) => this.inRegion(x, z), (x, y, z) => (W.tileAt(x, z) ? !!W.get(x, y, z) : null));
    if (!r.cells.length && !r.trees.length && !r.lamps.length) return { hid: r.hid, mesh: null };
    const gb = new GB(), deco = new GB();
    // per rij doorlopende stukken met hetzelfde materiaal en dezelfde hoogte samenvoegen (minder hoekpunten)
    r.cells.sort((a, b) => a.z - b.z || a.y - b.y || a.x - b.x);
    let i = 0;
    while (i < r.cells.length) {
      const c = r.cells[i], s = SURF[c.b];
      let j = i + 1;
      while (j < r.cells.length) { const d = r.cells[j]; if (d.z !== c.z || d.y !== c.y || d.x !== r.cells[j - 1].x + 1 || SURF[d.b] !== s) break; j++; }
      const xe = r.cells[j - 1].x + 1, top = c.y + 1 + LIFT;
      gb.poly([[c.x, top, c.z], [xe, top, c.z], [xe, top, c.z + 1], [c.x, top, c.z + 1]], [0, 1, 0], [s[0], s[1]], s[2]);
      for (let k = i; k < j; k++) {
        const e = r.cells[k];
        for (const [dx, dz, yb] of e.sides) {
          const xa = dx > 0 ? e.x + 1 + LIFT : e.x - (dx < 0 ? LIFT : 0), za = dz > 0 ? e.z + 1 + LIFT : e.z - (dz < 0 ? LIFT : 0);
          const q = dx ? [[xa, yb, e.z], [xa, top, e.z], [xa, top, e.z + 1], [xa, yb, e.z + 1]] : [[e.x, yb, za], [e.x, top, za], [e.x + 1, top, za], [e.x + 1, yb, za]];
          gb.poly(q, [dx, 0, dz], [s[0] === M.ASPHALT ? M.ASPHALT : M.CURB, 0.85], s[0] === M.ASPHALT ? C(1, 1, 1) : C(0.70, 0.69, 0.66));
        }
        if (e.line) deco.poly([[e.x + 0.1, top, e.z + 0.38], [e.x + 0.9, top, e.z + 0.38], [e.x + 0.9, top, e.z + 0.62], [e.x + 0.1, top, e.z + 0.62]], [0, 1, 0], [M.PLAIN, 0.6], C(0.88, 0.88, 0.86));
      }
      i = j;
    }
    // band (stoeprand) waar een tegel hoger ligt dan het asfalt ernaast: afgeschuind graniet bovenop de zijkant
    const mesh = new THREE.Mesh(gb.nv ? gb.build() : new THREE.BufferGeometry(), this.matSurf);
    mesh.name = 'realism-surface-chunk'; mesh.visible = gb.nv > 0; mesh.layers.enable(1); mesh.renderOrder = -1;
    if (deco.nv) { const d = new THREE.Mesh(deco.build(), this.matDecal); d.name = 'markering'; d.renderOrder = 0; mesh.add(d); mesh.geometry.addEventListener('dispose', () => d.geometry.dispose()); }
    if (r.trees.length) { this.chunkTrees.set(mesh, r.trees); this.treesDirty = true; }
    if (r.lamps.length) this.chunkLamps.set(mesh, r.lamps);
    this.stats.chunks++; this.stats.cells += r.cells.length;
    return { hid: r.hid, mesh };
  }

  rebuildTrees() {
    for (const [m] of this.chunkTrees) if (!m.parent) this.chunkTrees.delete(m); // chunk is weg (gelost of opnieuw gemesht)
    for (const S of this.treeSets || []) for (const m of [...S.near, ...S.far]) { m.dispose(); m.removeFromParent(); }
    const all = [];
    for (const list of this.chunkTrees.values()) for (const t of list) all.push(t);
    for (const t of all) { const h = Math.abs(Math.sin(t.x * 12.9898 + t.z * 78.233) * 43758.5453) % 1; t.v = Math.floor(h * 3); t.rot = h * 6.283 * 7 % 6.283; t.s = 0.85 + (h * 13 % 1) * 0.3; }
    this.treeSets = [];
    for (let sp = 0; sp < SPECIES.length; sp++) {
      const list = all.filter((t) => t.v === sp); if (!list.length) continue;
      const { hi, lo } = this.models[sp];
      const mk = (gb, mat, layers) => { const im = new THREE.InstancedMesh(this.geo(gb), mat, list.length); im.count = 0; im.frustumCulled = false; if (layers === 'both') im.layers.enable(1); else if (layers === 'shadow') im.layers.set(1); this.group.add(im); return im; };
      this.treeSets.push({ list, near: [mk(hi.wood, this.mat, 'both'), mk(hi.leaves, this.matLeaf, 'none'), mk(hi.proxy, this.mat, 'shadow')], far: [mk(lo.wood, this.mat, 'none'), mk(lo.leaves, this.matLeaf, 'none')] });
    }
    this.stats.trees = all.length; this.treesDirty = false; this.treeT = 0;
  }
  geo(gb) { this.geoCache ??= new Map(); let g = this.geoCache.get(gb); if (!g) { g = gb.build(); this.geoCache.set(gb, g); } return g; }

  update(dt) {
    this.treeT -= dt;
    if (this.treeT > 0) return;
    this.treeT = 0.5;
    let gone = false; for (const m of this.chunkTrees.keys()) if (!m.parent) { gone = true; break; }
    if (this.treesDirty || gone) this.rebuildTrees();
    const cam = this.g.camera.position;
    this.updateLamps(cam);
    for (const S of this.treeSets || []) {
      let a = 0, b = 0;
      for (const t of S.list) {
        this.q.setFromAxisAngle(this.up, t.rot); this.v.set(t.x, t.y, t.z); this.sc.setScalar(t.s); this.m4.compose(this.v, this.q, this.sc);
        if ((t.x - cam.x) ** 2 + (t.z - cam.z) ** 2 < 100 * 100) { for (const m of S.near) m.setMatrixAt(a, this.m4); a++; } else { for (const m of S.far) m.setMatrixAt(b, this.m4); b++; }
      }
      for (const m of S.near) { m.count = a; m.instanceMatrix.needsUpdate = true; }
      for (const m of S.far) { m.count = b; m.instanceMatrix.needsUpdate = true; }
    }
  }

  // de dichtstbijzijnde lantaarns als lichtpunten (zelfde shader als Megatower Plaza)
  updateLamps(cam) {
    const all = [];
    for (const [m, list] of this.chunkLamps) { if (!m.parent) { this.chunkLamps.delete(m); continue; } for (const l of list) all.push([l, (l.x - cam.x) ** 2 + (l.z - cam.z) ** 2]); }
    all.sort((a, b) => a[1] - b[1]);
    const L = all.slice(0, MAX_LAMPS); L.forEach(([l], i) => this.lampU.value[i].set(l.x, l.y, l.z, 1));
    this.lampNU.value = L.length; this.stats.lamps = all.length;
  }

  dispose() {
    for (const S of this.treeSets || []) for (const m of [...S.near, ...S.far]) m.dispose();
    for (const g of this.geoCache?.values() || []) g.dispose();
    for (const m of [this.mat, this.matDecal, this.matLeaf, this.matSurf]) m.dispose();
    this.leafTex.dispose(); this.group.removeFromParent();
  }
}
