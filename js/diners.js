// TERRANOVA 17.0 — personeel en klanten in de restaurants, cafés en snelbuffetten van Grand Central (stationshal en
// galerijen) en op het restaurantterras van de oostgalerij. Eenvoudige figuren (romp, benen en hoofd) als InstancedMesh:
// klanten zitten op de echte stoelen (gevonden in de inrichting van js/shops.js) met het gezicht naar de tafel, personeel
// staat achter de toonbank of de kassa, obers lopen heen en weer langs het terras. Hoe vol het is, hangt af van het uur
// (ontbijt, middag, avond) en van het aantal bewoners dat nu in die zaak is (js/society.js, als dat geladen is).
// Alleen zichtbaar in en rond de stationshal; daarbuiten kost het niets.
import * as THREE from 'three';
import { B } from './blocks.js';
import { shopBlock, SHOP_KINDS } from './shops.js';
import { HALL, GAL, HALL_SHOPS, GALLERY_SHOPS, RAIL_Z, SHOP_D } from './grandcentral.js';

const MAX = 600;
const hash = (a, b) => { let h = (a * 374761393 + b * 668265263) >>> 0; h = Math.imul(h ^ (h >>> 13), 1274126177) >>> 0; return ((h ^ (h >>> 16)) >>> 0) / 4294967296; };
const SHIRTS = [0x2e4a7a, 0xb03a2e, 0xe8e8e8, 0x2f5d3a, 0x1c1c1e, 0xd9a441, 0x7a3b6e, 0x5c7f9c, 0xc96a3d, 0x3a6b5e, 0xe08aa0];
const SKIN = [0xf1c9a5, 0xe0ac87, 0xc68a62, 0x8d5a3b, 0x5e3a24, 0xf5d7bd];
// drukte per uur (0..1): ontbijt, middag, avond
export function mealRush(h) { h = ((h % 24) + 24) % 24; const g = (c, w) => Math.exp(-(((h - c) / w) ** 2)); return Math.min(1, 0.08 + 0.45 * g(8, 1.2) + 0.9 * g(12.8, 1.3) + 1.0 * g(19.3, 1.6)); }

// alle plaatsen (wereldcoördinaten, zonder three.js: ook voor de tests)
export function dinerSpots() {
  const seats = [], staff = [], waiters = [];
  const rows = [['west', HALL_SHOPS.west, HALL.floor], ['east', HALL_SHOPS.east, HALL.floor], ['west', GALLERY_SHOPS.west, GAL.y], ['east', GALLERY_SHOPS.east, GAL.y]];
  for (const [row, list, F] of rows) for (const S of list) {
    const K = SHOP_KINDS[S.kind]; if (!K || !K.horeca) continue;
    const xOf = (v) => row === 'west' ? HALL.x0 + SHOP_D - v : HALL.x1 - SHOP_D + v, zOf = (u) => RAIL_Z + HALL.o0 + 1 + S.u0 + u;
    const at = (u, v) => (u < 1 || u > S.w - 2 || v < 1 || v > SHOP_D - 2) ? -1 : shopBlock(S, u, v, 1, SHOP_D, 5, true);
    for (let u = 1; u < S.w - 1; u++) for (let v = 1; v < SHOP_D - 4; v++) {
      const b = at(u, v);
      if (b === B.CHAIR) { // gezicht naar de tafel ernaast
        let face = null; for (const [du, dv] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) if (at(u + du, v + dv) === B.TABLE) { face = [xOf(v + dv) - xOf(v), zOf(u + du) - zOf(u)]; break; }
        seats.push({ x: xOf(v) + 0.5, y: F + 1, z: zOf(u) + 0.5, yaw: face ? Math.atan2(-face[0], -face[1]) : 0, shop: S.name, seed: seats.length });
      }
      if ((b === B.CASH_REGISTER || b === B.COUNTER) && (u + v) % 2 === 0 && staff.filter(q => q.shop === S.name).length < 2) { // personeel achter de toonbank (twee per zaak)
        const v2 = v + 1; if (at(u, v2) === 0) staff.push({ x: xOf(v2) + 0.5, y: F + 1, z: zOf(u) + 0.5, yaw: row === 'west' ? -Math.PI / 2 : Math.PI / 2, shop: S.name, seed: staff.length });
      }
    }
  }
  // terras op de oostgalerij: stoelen op o mod 8 = 2 en 4 rond een tafel op 3 (js/grandcentral.js gallery())
  const xT = HALL.x1 - (SHOP_D + 3) + 0.5;
  for (let o = -59; o < 70; o++) { const t = ((o % 8) + 8) % 8; if (t === 2 || t === 4) seats.push({ x: xT, y: GAL.y + 1, z: RAIL_Z + o + 0.5, yaw: t === 2 ? Math.PI : 0, shop: 'Terras', seed: seats.length }); }
  for (let i = 0; i < 4; i++) waiters.push({ x: HALL.x1 - (SHOP_D + 5) + 0.5, y: GAL.y + 1, z0: RAIL_Z - 55 + i * 30, z1: RAIL_Z - 35 + i * 30, seed: i });
  return { seats, staff, waiters };
}

export class Diners {
  constructor(g) {
    this.g = g; this.S = dinerSpots(); this.t = 0; this.next = 0; this.stats = { zittend: 0, personeel: 0, obers: 0 };
    const mat = new THREE.MeshBasicMaterial({ vertexColors: false });
    const body = new THREE.BoxGeometry(0.44, 0.62, 0.26), legs = new THREE.BoxGeometry(0.4, 0.5, 0.5), head = new THREE.BoxGeometry(0.24, 0.27, 0.24);
    this.body = new THREE.InstancedMesh(body, mat.clone(), MAX); this.legs = new THREE.InstancedMesh(legs, new THREE.MeshBasicMaterial({ color: 0x2b3038 }), MAX);
    this.head = new THREE.InstancedMesh(head, mat.clone(), MAX);
    this.group = new THREE.Group(); for (const m of [this.body, this.legs, this.head]) { m.frustumCulled = false; m.count = 0; this.group.add(m); }
    g.scene.add(this.group); this.m = new THREE.Matrix4(); this.q = new THREE.Quaternion(); this.e = new THREE.Euler(); this.c = new THREE.Color();
  }
  near() { const p = this.g.player.pos; return p.x > HALL.x0 - 60 && p.x < HALL.x1 + 60 && p.z > RAIL_Z + HALL.o0 - 60 && p.z < RAIL_Z + HALL.o1 + 60 && p.y > HALL.floor - 4; }
  occupancy(shop, h) {
    let r = mealRush(h);
    const soc = this.g.society && this.g.society.soc; // bewoners die nu in deze zaak zijn, maken het voller
    if (soc && shop !== 'Terras') { this.crowd = this.crowd || new Map(); let c = this.crowd.get(shop); if (c === undefined) { const s = soc.shoppersAt(shop, h, this.g.society.dow()); c = s ? s.nu : 0; this.crowd.set(shop, c); } r = Math.min(1, r + c * 0.08); }
    return r;
  }
  put(i, x, y, z, yaw, seated, shirt, skin) {
    const { m, q, e } = this; e.set(0, yaw, 0); q.setFromEuler(e);
    const bodyY = seated ? y + 0.5 + 0.31 : y + 0.85 + 0.31;
    m.compose(new THREE.Vector3(x, bodyY, z), q, new THREE.Vector3(1, 1, 1)); this.body.setMatrixAt(i, m);
    if (seated) { const fx = -Math.sin(yaw) * 0.18, fz = -Math.cos(yaw) * 0.18; m.compose(new THREE.Vector3(x + fx, y + 0.42, z + fz), q, new THREE.Vector3(1, 0.3, 1)); }
    else m.compose(new THREE.Vector3(x, y + 0.425, z), q, new THREE.Vector3(1, 1.7, 0.5));
    this.legs.setMatrixAt(i, m);
    m.compose(new THREE.Vector3(x, bodyY + 0.46, z), q, new THREE.Vector3(1, 1, 1)); this.head.setMatrixAt(i, m);
    this.body.setColorAt(i, this.c.setHex(shirt)); this.head.setColorAt(i, this.c.setHex(skin));
  }
  // wie zit er nu (opnieuw bepaald om de 30 s speltijd)
  layout() {
    const h = this.g.settings.hour ?? 12, slot = Math.floor((this.g.clock || 0) / 30); this.crowd = null;
    let n = 0; this.stats = { zittend: 0, personeel: 0, obers: 0 };
    for (const s of this.S.seats) { if (n >= MAX - 40) break; if (hash(s.seed, slot) < this.occupancy(s.shop, h)) { this.put(n++, s.x, s.y, s.z, s.yaw, true, SHIRTS[Math.floor(hash(s.seed, 7 + slot) * SHIRTS.length)], SKIN[Math.floor(hash(s.seed, 3) * SKIN.length)]); this.stats.zittend++; } }
    const open = h >= 6.5 && h < 23;
    if (open) for (const s of this.S.staff) { if (n >= MAX - 8) break; this.put(n++, s.x, s.y, s.z, s.yaw, false, 0x1c1c1e, SKIN[Math.floor(hash(s.seed, 5) * SKIN.length)]); this.stats.personeel++; }
    this.fixed = n; this.waiterN = open ? this.S.waiters.length : 0; this.stats.obers = this.waiterN;
    this.setCount(n + this.waiterN);
  }
  setCount(n) { for (const m of [this.body, this.legs, this.head]) { m.count = n; m.instanceMatrix.needsUpdate = true; if (m.instanceColor) m.instanceColor.needsUpdate = true; } }
  update(dt) {
    const vis = this.near(); this.group.visible = vis; if (!vis) return;
    this.t += dt;
    if (this.t >= this.next) { this.next = this.t + 30; this.layout(); }
    // obers: heen en weer langs het terras, korte stops bij de tafels
    for (let i = 0; i < this.waiterN; i++) {
      const W = this.S.waiters[i], ph = (this.t * 0.12 + W.seed * 0.37) % 2, k = ph < 1 ? ph : 2 - ph, s = Math.min(1, Math.max(0, (k - 0.1) / 0.8));
      const z = W.z0 + (W.z1 - W.z0) * s; this.put(this.fixed + i, W.x, W.y, z, ph < 1 ? Math.PI : 0, false, 0xf2f2f2, SKIN[W.seed % SKIN.length]);
    }
    if (this.waiterN) this.setCount(this.fixed + this.waiterN);
  }
  dispose() { this.group.traverse(o => { o.geometry?.dispose(); o.material?.dispose?.(); }); this.group.removeFromParent(); }
}
