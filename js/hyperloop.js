// TERRANOVA 16.1 — hyperloop Grand Central ↔ Luchthaven. Fictief toekomstconcept, geen bestaande of bewezen techniek.
// Eén capsule pendelt in een eigen buis (js/grandcentral.js: buis en terminals). Fysisch eenvoudig maar consistent:
// snelheidsprofiel uit de route berekend met optrekken en remmen van 2,5 m/s², een zijdelingse versnelling van hoogstens
// 2 m/s² in de bochten en een topsnelheid van 70 m/s (252 km/u). Dienstregeling zoals de reisplanner
// (js/megaplan.js: om de 5 minuten, 45 s aan de terminal): vertrek A op :xx:14 + k·5 min, vertrek B 2,5 min later.
// Deuren: openen 2 s na aankomst, sluiten 4 s voor vertrek; een speler in de capsule rijdt mee (geen natuurkunde),
// een speler in de buis houdt de capsule tegen (veiligheid).
import * as THREE from 'three';
import { hyperPath, HYPER, RAIL_Z } from './grandcentral.js';
import { HYPER_HEADWAY, HYPER_DWELL } from './megaplan.js';

const A_MAX = 2.5, LAT = 2.0, V_MAX = 70, LEN = 14, W = 2.6, H = 2.7;
// TERRANOVA 17.0: holle capsule. Lokale assen: x = rijrichting (lengte), z = dwars, y = omhoog; de wanden botsen
// (game.collides → hits()), de deuropeningen alleen als de schuifdeuren open zijn. Deuren op x = ±3,5 aan beide zijden,
// precies voor de openingen in de perronschermen (js/grandcentral.js: dock ± 3..4, de capsule staat op dock + 0,5).
const HL = LEN / 2, HW = W / 2, END = HL - 0.3, DOORX = [-3.5, 3.5], DOORW = 1.8, WALL = 0.08;
const SEATS = []; // [x, z] van elke zitplaats (lokaal), zitvlak naar voren (+x)
for (const x of [-6.0, -5.1, -2.0, -1.1, -0.2, 0.7, 1.6, 5.1, 6.0]) for (const z of [-0.82, 0.82]) SEATS.push([x, z]);
const CAMS = ['passagier', 'raam', 'binnen', 'buiten'];
const CAM_NAME = { passagier: '👁 Passagier', raam: '🪟 Raamcamera', binnen: '🎥 Binnenaanzicht', buiten: '🚄 Buitencamera' };
// doos met ingebakken schaduw per vlak (de voertuigen in deze game zijn onbelicht: MeshBasicMaterial met vertexkleuren)
function shadedBox(w, h, d, color) {
  const geo = new THREE.BoxGeometry(w, h, d), n = geo.attributes.normal, c = new THREE.Color(color), col = new Float32Array(n.count * 3);
  for (let i = 0; i < n.count; i++) { const ny = n.getY(i), nx = Math.abs(n.getX(i)); const f = ny > 0.5 ? 1.0 : ny < -0.5 ? 0.55 : nx > 0.5 ? 0.78 : 0.88; col[i * 3] = c.r * f; col[i * 3 + 1] = c.g * f; col[i * 3 + 2] = c.b * f; }
  geo.setAttribute('color', new THREE.BufferAttribute(col, 3)); return geo;
}
export class Hyperloop {
  constructor(g) {
    this.g = g;
    // route met snelheidsprofiel; de capsule rijdt in het midden van de buis (blokken o-1..o+1 → midden o + 0,5)
    const P = hyperPath().map(([x, y, z]) => [x + 0.5, y, z + 0.5]); this.P = P; const n = P.length; this.cum = new Float64Array(n); this.vlim = new Float64Array(n);
    for (let i = 1; i < n; i++) this.cum[i] = this.cum[i - 1] + Math.hypot(P[i][0] - P[i - 1][0], P[i][2] - P[i - 1][2]);
    for (let i = 0; i < n; i++) {
      const a = P[Math.max(0, i - 2)], b = P[i], c = P[Math.min(n - 1, i + 2)];
      const h1 = Math.atan2(b[2] - a[2], b[0] - a[0]), h2 = Math.atan2(c[2] - b[2], c[0] - b[0]);
      let dh = Math.abs(h2 - h1); if (dh > Math.PI) dh = 2 * Math.PI - dh;
      const ds = Math.hypot(c[0] - a[0], c[2] - a[2]) / 2 || 1, R = dh > 1e-4 ? ds / dh : 1e9;
      this.vlim[i] = Math.min(V_MAX, Math.sqrt(LAT * R));
    }
    this.vlim[0] = 0; this.vlim[n - 1] = 0;
    for (let i = 1; i < n; i++) this.vlim[i] = Math.min(this.vlim[i], Math.sqrt(this.vlim[i - 1] ** 2 + 2 * A_MAX * (this.cum[i] - this.cum[i - 1])));
    for (let i = n - 2; i >= 0; i--) this.vlim[i] = Math.min(this.vlim[i], Math.sqrt(this.vlim[i + 1] ** 2 + 2 * A_MAX * (this.cum[i + 1] - this.cum[i])));
    this.tAt = new Float64Array(n);
    for (let i = 1; i < n; i++) { const v = Math.max(0.5, (this.vlim[i] + this.vlim[i - 1]) / 2); this.tAt[i] = this.tAt[i - 1] + (this.cum[i] - this.cum[i - 1]) / v; }
    this.rideT = this.tAt[n - 1]; this.len = this.cum[n - 1]; this.vtop = Math.max(...this.vlim);
    this.build();
    this.door = 0; this.state = 'A'; this.s = 0; this.v = 0; this.hold = 0; this.events = { vertrek: 0, aankomst: 0, gestopt: 0, meegereden: 0, ingestapt: 0, uitgestapt: 0, gezeten: 0 };
    this.seat = -1; this.auto = null; this.cam = 'passagier'; this.wasInside = false;
    this.t0 = (g.settings.hour ?? 12) * 3600 - (g.clock || 0);
    this.place();
  }
  // ---------- model: holle carrosserie met deuropeningen, ramen, stoelen, licht en schermen ----------
  build() {
    const grp = new THREE.Group(), DS = THREE.DoubleSide;
    const mat = new THREE.MeshBasicMaterial({ vertexColors: true, side: DS });
    const glass = new THREE.MeshBasicMaterial({ color: 0x9fd8ff, transparent: true, opacity: 0.28, depthWrite: false, side: DS });
    const glow = new THREE.MeshBasicMaterial({ color: 0xfff3d6, toneMapped: false });
    const cyan = new THREE.MeshBasicMaterial({ color: 0x00d8f0, toneMapped: false });
    const add = (geo, m, x, y, z) => { const o = new THREE.Mesh(geo, m); o.position.set(x, y, z); grp.add(o); return o; };
    const BODY = 0xe9eef3, DARK = 0x1d2733, TRIM = 0x8a96a3;
    // wanden per zijde: stukken tussen de deuropeningen (onder: plint, midden: ramen, boven: dakrand)
    const cuts = [-END, DOORX[0] - DOORW / 2, DOORX[0] + DOORW / 2, DOORX[1] - DOORW / 2, DOORX[1] + DOORW / 2, END];
    for (const side of [-1, 1]) {
      for (let k = 0; k < cuts.length; k += 2) {
        const x0 = cuts[k], x1 = cuts[k + 1], w = x1 - x0, cx = (x0 + x1) / 2, z = side * HW;
        add(shadedBox(w, 0.95, WALL, BODY), mat, cx, 0.475, z);
        add(shadedBox(w, 0.5, WALL, BODY), mat, cx, H - 0.25, z);
        add(new THREE.BoxGeometry(w - 0.1, 1.2, 0.03), glass, cx, 1.55, z);
        for (const px of [x0 + 0.05, x1 - 0.05]) add(shadedBox(0.1, 1.25, WALL + 0.02, DARK), mat, px, 1.55, z); // raamstijlen
        add(shadedBox(w, 0.08, WALL + 0.04, 0x00bcd4), cyan, cx, 0.62, z * 1.002);   // lichtband
      }
      for (const dx of DOORX) add(shadedBox(DOORW, H - 2.1, WALL, BODY), mat, dx, 2.1 + (H - 2.1) / 2, side * HW); // bovendorpel
    }
    // vloer, plafond, kopwanden, neuzen
    add(shadedBox(2 * END, 0.06, W - 0.04, 0x59626e), mat, 0, 0.03, 0);
    add(shadedBox(2 * END, 0.08, W + 0.06, BODY), mat, 0, H - 0.04, 0);
    add(shadedBox(2 * END - 0.6, 0.04, 0.36, 0xfff3d6), glow, 0, H - 0.1, 0);               // plafondlicht
    for (const sx of [-1, 1]) {
      add(shadedBox(0.08, H, W, BODY), mat, sx * END, H / 2, 0);
      const nose = new THREE.Mesh(new THREE.SphereGeometry(1, 20, 12, 0, Math.PI * 2, 0, Math.PI / 2), new THREE.MeshBasicMaterial({ color: BODY, side: DS }));
      nose.scale.set(H / 2, 2.2, HW); // na de draaiing om z: y van de bol = rijrichting nose.rotation.z = sx * -Math.PI / 2; nose.position.set(sx * END, H / 2, 0); grp.add(nose);
      const visor = new THREE.Mesh(new THREE.SphereGeometry(1, 16, 8, 0, Math.PI * 2, 0, Math.PI / 3), new THREE.MeshBasicMaterial({ color: 0x14202c }));
      visor.scale.set(H / 2 + 0.02, 2.22, HW + 0.02); visor.rotation.z = sx * -Math.PI / 2; visor.rotation.x = 0; visor.position.set(sx * END, H / 2 + 0.1, 0); grp.add(visor);
      add(shadedBox(0.06, 0.14, W - 0.4, 0xffffff), new THREE.MeshBasicMaterial({ color: sx > 0 ? 0xffffff : 0xff3030, toneMapped: false }), sx * (END + 2.1), 0.9, 0); // koplamp / sluitlicht
    }
    // stoelen (zitvlak + rugleuning), naar voren gericht
    const seatG = shadedBox(0.5, 0.45, 0.5, 0x23406e), backG = shadedBox(0.12, 0.75, 0.5, 0x23406e);
    for (const [x, z] of SEATS) { add(seatG, mat, x, 0.25, z); add(backG, mat, x - 0.26, 0.8, z); }
    // leuningen bij de deuren
    for (const dx of DOORX) add(new THREE.CylinderGeometry(0.03, 0.03, H - 0.2, 6), new THREE.MeshBasicMaterial({ color: 0xc0c8d0 }), dx, H / 2, 0);
    // informatieschermen aan beide kopwanden (binnen)
    this.screen = document.createElement('canvas'); this.screen.width = 256; this.screen.height = 64;
    this.screenTex = new THREE.CanvasTexture(this.screen); this.screenTex.colorSpace = THREE.SRGBColorSpace;
    const scrM = new THREE.MeshBasicMaterial({ map: this.screenTex, toneMapped: false });
    for (const sx of [-1, 1]) { const m = add(new THREE.PlaneGeometry(1.6, 0.4), scrM, sx * (END - 0.06), 2.2, 0); m.rotation.y = sx > 0 ? -Math.PI / 2 : Math.PI / 2; }
    // schuifdeuren: vier bladen buiten op de wand, schuiven over het raamstuk naar buiten toe
    this.doors = [];
    for (const side of [-1, 1]) for (const dx of DOORX) {
      const d = new THREE.Group();
      const leaf = new THREE.Mesh(shadedBox(DOORW, 2.08, 0.05, 0xd5dde5), mat); leaf.position.y = 1.04; d.add(leaf);
      const win = new THREE.Mesh(new THREE.BoxGeometry(DOORW - 0.5, 1.0, 0.06), glass); win.position.y = 1.5; d.add(win);
      d.position.set(dx, 0, side * (HW + 0.06)); d.userData = { dx, side }; grp.add(d); this.doors.push(d);
    }
    this.mesh = grp; this.g.scene.add(grp);
  }
  get seated() { return this.seat >= 0; }
  // klok in seconden sinds middernacht (zoals de planner)
  now() { return this.t0 + (this.g.clock || 0); }
  // waar is de capsule op tijd t? (fase in de cyclus van 5 minuten)
  phaseAt(t) {
    const h = HYPER_HEADWAY, offA = 74, offB = offA + h / 2; // planner: (id.length · 37) mod h, terug een halve cyclus later
    const c = ((t - offA) % h + h) % h;                       // seconden sinds het vertrek uit A
    if (c < this.rideT) return { state: 'AB', tt: c, dwellLeft: 0 };
    const cb = ((t - offB) % h + h) % h;
    if (cb < this.rideT && c >= h / 2) return { state: 'BA', tt: cb, dwellLeft: 0 };
    return c < h / 2 ? { state: 'B', tt: 0, dwellLeft: h / 2 - c } : { state: 'A', tt: 0, dwellLeft: h - c };
  }
  sAtT(tt) { let lo = 0, hi = this.tAt.length - 1; while (hi - lo > 1) { const m = (lo + hi) >> 1; if (this.tAt[m] <= tt) lo = m; else hi = m; } const f = (tt - this.tAt[lo]) / ((this.tAt[hi] - this.tAt[lo]) || 1); return this.cum[lo] + (this.cum[hi] - this.cum[lo]) * Math.max(0, Math.min(1, f)); }
  posAt(s, out = {}) {
    const c = this.cum, P = this.P; let lo = 0, hi = c.length - 1; s = Math.max(0, Math.min(this.len, s));
    while (hi - lo > 1) { const m = (lo + hi) >> 1; if (c[m] <= s) lo = m; else hi = m; }
    const f = (s - c[lo]) / ((c[hi] - c[lo]) || 1), a = P[lo], b = P[hi];
    out.x = a[0] + (b[0] - a[0]) * f; out.y = a[1] + (b[1] - a[1]) * f; out.z = a[2] + (b[2] - a[2]) * f; out.yaw = Math.atan2(-(b[2] - a[2]), b[0] - a[0]);
    return out;
  }
  // iemand in de buis (niet in de capsule) vóór de capsule? dan niet vertrekken
  blocked() {
    const p = this.g.player.pos; if (this.ride || this.insideCab(p)) return false;
    if (Math.abs(p.y - (HYPER.y + 1)) > 3) return false;
    for (let s = 0; s < this.len; s += 6) { const q = this.posAt(s); if (Math.hypot(q.x - p.x, q.z - p.z) < 1.8 && !this.inTerminal(p)) return true; }
    // in de terminal: in de buis vóór of achter de capsule, of in een deuropening
    if (this.inTerminal(p)) { const l = this.localOf(p); if (Math.abs(l.z) < HW + 0.45 && Math.abs(l.x) < HL + 6 && !this.insideCab(p)) return true; }
    return false;
  }
  inTerminal(p) { const o = p.z - RAIL_Z; return (p.x >= HYPER.A.x0 && p.x <= HYPER.A.x1 && Math.abs(o - HYPER.A.o) <= 8) || (p.x >= HYPER.B.x0 && p.x <= HYPER.B.x1 && Math.abs(o - HYPER.B.o) <= 8); }
  riding() { return !!this.ride; }
  // neemt de capsule de speler over? (rit, zitplaats of automatisch in- en uitstappen met de knop)
  controls() { return !!this.ride || this.seat >= 0 || !!this.auto; }
  atStation() { return this.state === 'A' || this.state === 'B'; }
  // ---------- botsingen: wanden, kopse kanten met neus, stoelen; deuropeningen alleen als de deuren open zijn ----------
  rects() {
    const r = [], gap = this.door > 0.15 ? (DOORW / 2) * Math.min(1, this.door) - 0.02 : 0;
    for (const side of [-1, 1]) {
      const z0 = side > 0 ? HW - WALL : -HW - WALL, z1 = side > 0 ? HW + WALL : -HW + WALL;
      let x = -END;
      for (const dx of DOORX) { if (gap > 0) { r.push([x, dx - gap, z0, z1, H]); x = dx + gap; } }
      r.push([x, END, z0, z1, H]);
    }
    r.push([END - 0.04, HL + 2.3, -HW - WALL, HW + WALL, H], [-HL - 2.3, -END + 0.04, -HW - WALL, HW + WALL, H]);
    for (const [x, z] of SEATS) r.push([x - 0.32, x + 0.25, z - 0.25, z + 0.25, 0.95]);
    return r;
  }
  hits(px, py, pz) {
    const q = this.posAt(this.s); if (Math.abs(px - q.x) > HL + 4 || Math.abs(pz - q.z) > HL + 4) return false;
    if (py >= q.y + H || py + 1.8 <= q.y) return false;
    const l = this.localOf({ x: px, z: pz }), R = 0.3;
    for (const [x0, x1, z0, z1, top] of this.rects()) {
      if (py >= q.y + top) continue;
      const dx = Math.max(x0 - l.x, 0, l.x - x1), dz = Math.max(z0 - l.z, 0, l.z - z1);
      if (dx * dx + dz * dz < R * R) return true;
    }
    return false;
  }
  insideCab(p) { const l = this.localOf(p), q = this.posAt(this.s); return Math.abs(l.x) < END && Math.abs(l.z) < HW && p.y > q.y - 0.5 && p.y < q.y + 1.2; }
  update(dt) {
    const t = this.now(), ph = this.phaseAt(t), g = this.g, p = g.player.pos;
    // veiligheid: vertrek uitstellen zolang er iemand in de buis of in een deuropening staat
    if ((ph.state === 'AB' || ph.state === 'BA') && this.state !== ph.state && this.blocked()) { this.t0 -= dt; this.hold += dt; if (this.hold > 2 && !this.warned) { this.warned = true; this.events.gestopt++; g.toast?.('🚄 De hyperloop vertrekt niet: er staat iemand in de buis of in de deuropening'); } this.door = Math.min(1, this.door + dt); this.place(); this.updateHud(dt); return; }
    this.warned = false; this.hold = 0;
    if (ph.state !== this.state) {
      if (ph.state === 'AB' || ph.state === 'BA') {
        this.events.vertrek++; this.auto = null;
        if (this.insideCab(p)) { const l = this.localOf(p); this.ride = { off: { x: l.x, z: l.z } }; this.events.meegereden++; const to = ph.state === 'AB' ? 'Hyperloop Luchthaven' : 'Hyperloop Grand Central'; g.toast?.(`🚄 Vertrek naar ${to} · V = camera`); this.say(`De hyperloop vertrekt naar ${to}. Blijf tijdens de rit in de capsule.`); }
      } else {
        this.events.aankomst++;
        if (this.ride) { const l = this.ride.off; this.ride = null; this.aankondiging = false; const at = ph.state === 'B' ? 'Hyperloop Luchthaven' : 'Hyperloop Grand Central'; g.toast?.('🚄 Aangekomen: ' + at + ' · de deuren gaan open'); this.say(`${at}. De deuren openen aan beide zijden.`); const q = this.posAt(ph.state === 'B' ? this.len : 0), c = Math.cos(q.yaw), sn = Math.sin(q.yaw); p.x = q.x + l.x * c + l.z * sn; p.z = q.z - l.x * sn + l.z * c; p.y = q.y + 0.02; }
      }
      this.state = ph.state;
    }
    const ride = ph.state === 'AB' || ph.state === 'BA';
    this.s = ride ? (ph.state === 'AB' ? this.sAtT(ph.tt) : this.len - this.sAtT(ph.tt)) : (ph.state === 'A' ? 0 : this.len);
    this.v = ride ? this.vAt(ph.state === 'AB' ? this.s : this.len - this.s) : 0;
    this.left = ride ? this.rideT - ph.tt : 0; this.dir = ph.state === 'AB' || ph.state === 'A' ? 'B' : 'A'; this.prog = ride ? ph.tt / this.rideT : ph.state === 'A' || ph.state === 'B' ? 0 : 1;
    if (ride && this.ride && this.left < 20 && !this.aankondiging) { this.aankondiging = true; const at = ph.state === 'AB' ? 'Hyperloop Luchthaven' : 'Hyperloop Grand Central'; g.toast?.('🚄 We naderen ' + at); this.say('We naderen ' + at + '.'); }
    // deuren: open tijdens het halteren (niet de eerste 2 s, niet de laatste 4 s); waarschuwing bij het sluiten
    const want = !ride && ph.dwellLeft > 4 && ph.dwellLeft < (HYPER_HEADWAY / 2) - 2 ? 1 : 0;
    if (want === 0 && this.door > 0.99 && !ride && this.insideOrNear(p)) { g.toast?.('🚄 De deuren sluiten'); this.beep(); }
    this.door += Math.sign(want - this.door) * Math.min(Math.abs(want - this.door), dt * 0.8);
    this.place();
    // in een deuropening terwijl de deur sluit: naar de dichtstbijzijnde kant geduwd (nooit in de wand vast)
    if (!this.controls() && this.door < 0.9 && this.door > 0) { const l = this.localOf(p), q = this.posAt(this.s); if (p.y > q.y - 0.5 && p.y < q.y + 2 && Math.abs(l.x) < END && Math.abs(Math.abs(l.z) - HW) < 0.4) { const inside = Math.abs(l.z) < HW; this.setLocal(l.x, Math.sign(l.z || 1) * (inside ? HW - 0.42 : HW + 0.45)); } }
    if (this.auto) this.updateAuto(dt);
    else if (this.ride || this.seat >= 0) {
      if (this.seat >= 0) { const [sx, sz] = SEATS[this.seat]; if (this.ride) this.ride.off = { x: sx, z: sz }; else this.setLocal(sx, sz); }
      else this.walk(dt);
      if (this.ride) { const o = this.ride.off; this.setLocal(o.x, o.z); }
      g.player.vel.set(0, 0, 0); g.player.onGround = true;
    }
    if (this.seat >= 0 && !this.ride) { const [sx, sz] = SEATS[this.seat]; this.setLocal(sx, sz); }
    this.updateHud(dt);
  }
  setLocal(lx, lz) { const q = this.posAt(this.s), c = Math.cos(q.yaw), s = Math.sin(q.yaw), p = this.g.player.pos; p.x = q.x + lx * c + lz * s; p.z = q.z - lx * s + lz * c; p.y = q.y + 0.02; }
  // lopen in de rijdende capsule: zelfde toetsen en joystick, botsingen tegen wanden en stoelen, deuren blijven dicht
  walk(dt) {
    const g = this.g, k = g.keys, pl = g.player; let fx = 0, fz = 0;
    if (k.has('KeyW') || k.has('ArrowUp')) fz -= 1; if (k.has('KeyS') || k.has('ArrowDown')) fz += 1;
    if (k.has('KeyA') || k.has('ArrowLeft')) fx -= 1; if (k.has('KeyD') || k.has('ArrowRight')) fx += 1;
    fx += g.joy?.x || 0; fz += g.joy?.y || 0; const len = Math.hypot(fx, fz); if (len > 1) { fx /= len; fz /= len; }
    if (!len) return;
    const sp = 3.2 * dt, sn = Math.sin(pl.yaw), cs = Math.cos(pl.yaw);
    const wx = (fx * cs + fz * sn) * sp, wz = (-fx * sn + fz * cs) * sp;
    const q = this.posAt(this.s), c = Math.cos(q.yaw), s = Math.sin(q.yaw);
    const o = this.ride.off, dlx = wx * c - wz * s, dlz = wx * s + wz * c;
    const free = (x, z) => { if (Math.abs(x) > END - 0.32 || Math.abs(z) > HW - WALL - 0.31) return false; for (const [x0, x1, z0, z1, top] of this.rects()) { if (top > 2) continue; const dx = Math.max(x0 - x, 0, x - x1), dz = Math.max(z0 - z, 0, z - z1); if (dx * dx + dz * dz < 0.09) return false; } return true; };
    if (free(o.x + dlx, o.z)) o.x += dlx; if (free(o.x, o.z + dlz)) o.z += dlz;
  }
  insideOrNear(p) { const l = this.localOf(p), q = this.posAt(this.s); return Math.abs(l.x) < HL + 1 && Math.abs(l.z) < HW + 3 && Math.abs(p.y - q.y) < 2; }
  // ---------- interactie (E of ✋): instappen, plaats nemen, opstaan, uitstappen ----------
  actionFor() {
    const p = this.g.player.pos; if (!this.insideOrNear(p)) return null;
    if (this.auto) return null;
    if (this.seat >= 0) return { label: 'Opstaan', run: () => { this.seat = -1; this.g.toast('Opgestaan'); } };
    const inCab = this.insideCab(p) || this.ride;
    if (inCab) {
      if (this.atStation() && this.door > 0.95) {
        const l = this.ride ? this.ride.off : this.localOf(p), dIn = this.nearestSeat(l);
        if (DOORX.some(dx => Math.abs(l.x - dx) < 0.9)) return { label: 'Uitstappen', run: () => this.startAuto(false) }; // bij een deur
        return { label: 'Plaats nemen', run: () => this.sitDown(dIn.i) };
      }
      const l = this.ride ? this.ride.off : this.localOf(p), dIn = this.nearestSeat(l);
      return { label: 'Plaats nemen', run: () => this.sitDown(dIn.i) };
    }
    if (this.atStation() && this.door > 0.95) return { label: 'Instappen in de hyperloop', run: () => this.startAuto(true) };
    return null;
  }
  nearestSeat(l) { let best = { i: 0, d: 1e9 }; SEATS.forEach(([x, z], i) => { const d = Math.hypot(x - l.x, z - l.z); if (d < best.d) best = { i, d }; }); return best; }
  sitDown(i) { this.seat = i; this.events.gezeten++; this.g.player.yaw = this.posAt(this.s).yaw - Math.PI / 2; this.g.toast('🪑 Je zit · E = opstaan · V = camera'); }
  // de knop: rustig door de dichtstbijzijnde deur naar binnen (gangpad) of naar buiten (perron)
  startAuto(inward) {
    const p = this.g.player.pos, l = this.localOf(p); let best = null;
    for (const side of [-1, 1]) for (const dx of DOORX) { const d = Math.hypot(l.x - dx, l.z - side * (inward ? HW + 1 : 0.5)); if (!best || d < best.d) best = { d, dx, side }; }
    const pts = inward ? [[best.dx, best.side * (HW + 0.8)], [best.dx, best.side * (HW - 0.6)], [best.dx, 0]] : [[best.dx, best.side * 0.3], [best.dx, best.side * (HW - 0.5)], [best.dx, best.side * (HW + 1.2)]];
    this.auto = { pts, i: 0, inward, from: [l.x, l.z] };
  }
  updateAuto(dt) {
    const a = this.auto; if (!a) return; const [tx, tz] = a.pts[a.i], [fx, fz] = a.from; const d = Math.hypot(tx - fx, tz - fz), st = 2.2 * dt;
    if (d <= st) { a.from = [tx, tz]; a.i++; if (a.i >= a.pts.length) { this.auto = null; this.setLocal(tx, tz); if (a.inward) { this.events.ingestapt++; this.g.toast('🚄 Ingestapt · E = plaats nemen'); } else { this.events.uitgestapt++; this.g.toast('🚄 Uitgestapt'); } return; } }
    else a.from = [fx + (tx - fx) / d * st, fz + (tz - fz) / d * st];
    this.setLocal(a.from[0], a.from[1]); this.g.player.vel.set(0, 0, 0);
    if (this.door < 0.5 && !a.inward) { this.auto = null; } // deur dicht: knop afgebroken
  }
  // ---------- camera's tijdens de rit (V) ----------
  cycleCam() { this.cam = CAMS[(CAMS.indexOf(this.cam) + 1) % CAMS.length]; this.g.toast(CAM_NAME[this.cam]); }
  placeCamera(cam) {
    if (!(this.ride || this.seat >= 0) || this.cam === 'passagier') return false;
    const q = this.posAt(this.s), c = Math.cos(q.yaw), s = Math.sin(q.yaw), back = this.dir === 'A' ? -1 : 1; // rijrichting in lokale x
    const W2 = (lx, ly, lz) => new THREE.Vector3(q.x + lx * c + lz * s, q.y + ly, q.z - lx * s + lz * c);
    let from, to;
    if (this.cam === 'raam') { const o = this.ride ? this.ride.off : { x: 0, z: 0 }, sd = o.z >= 0 ? 1 : -1; from = W2(o.x, 1.45, sd * (HW - 0.35)); to = W2(o.x + back * 6, 1.1, sd * 30); }
    else if (this.cam === 'binnen') { from = W2(-back * (END - 0.4), 2.2, 0); to = W2(back * END, 1.0, 0); }
    else { from = W2(-back * (HL + 10), 4.2, 3.5); to = W2(back * 4, 1.2, 0); }
    cam.position.copy(from); cam.lookAt(to); return true;
  }
  // ---------- rit-HUD, schermen en omroep ----------
  updateHud(dt) {
    const p = this.g.player.pos, show = !!this.ride || this.seat >= 0 || (this.insideCab(p) && this.insideOrNear(p));
    if (!this.hud && show) { const h = document.createElement('div'); h.id = 'hyper-hud'; (this.g.ui?.root || document.body).appendChild(h); this.hud = h; }
    if (this.hud) this.hud.hidden = !show;
    this.scrT = (this.scrT || 0) + (dt || 0); if (this.scrT < 0.25) return; this.scrT = 0;
    const to = this.dir === 'B' ? 'Luchthaven' : 'Grand Central', kmh = Math.round(this.v * 3.6), ride = this.state === 'AB' || this.state === 'BA';
    const ph = this.phaseAt(this.now()), wait = ride ? `aankomst over ${Math.max(0, Math.round(this.left))} s` : `vertrek over ${Math.max(0, Math.round(ph.dwellLeft - 0))} s`;
    if (show && this.hud) this.hud.innerHTML = `<b>🚄 Hyperloop → ${to}</b> · ${kmh} km/u · ${wait}<div class="hh-bar"><i style="width:${Math.round(this.prog * 100)}%"></i></div><span class="hh-sub">${this.seat >= 0 ? 'zittend' : 'staand'} · ${CAM_NAME[this.cam]} (V) · E = ${this.seat >= 0 ? 'opstaan' : 'plaats nemen'}</span>`;
    const ctx = this.screen.getContext('2d'); ctx.fillStyle = '#06121c'; ctx.fillRect(0, 0, 256, 64);
    ctx.fillStyle = '#00e5ff'; ctx.font = 'bold 18px sans-serif'; ctx.fillText('→ ' + to, 8, 22);
    ctx.fillStyle = '#ffd36a'; ctx.font = '15px sans-serif'; ctx.fillText(ride ? `${kmh} km/u · nog ${Math.max(0, Math.round(this.left))} s` : (this.door > 0.5 ? 'Deuren open · instappen' : 'Deuren dicht'), 8, 42);
    ctx.fillStyle = '#23394a'; ctx.fillRect(8, 50, 240, 8); ctx.fillStyle = '#00e5ff'; ctx.fillRect(8, 50, 240 * this.prog, 8);
    this.screenTex.needsUpdate = true;
  }
  say(text) { try { this.g.sounds?.chime(); if (this.g.settings?.voice !== false) setTimeout(() => this.g.announce?.(text), 900); } catch { /* geen spraak */ } } // 17.0: omroepgong eerst
  beep() { try { this.g.sounds?.doorWarn(); } catch { /* geen geluid */ } }
  vAt(s) { const c = this.cum; let lo = 0, hi = c.length - 1; while (hi - lo > 1) { const m = (lo + hi) >> 1; if (c[m] <= s) lo = m; else hi = m; } return this.vlim[lo]; }
  inside(p) { return this.insideCab(p); }
  localOf(p) { const q = this.posAt(this.s), dx = p.x - q.x, dz = p.z - q.z, c = Math.cos(q.yaw), s = Math.sin(q.yaw); return { x: dx * c - dz * s, z: dx * s + dz * c }; }
  place() {
    const q = this.posAt(this.s); this.mesh.position.set(q.x, q.y, q.z); this.mesh.rotation.y = q.yaw;
    for (const d of this.doors) d.position.x = d.userData.dx + Math.sign(d.userData.dx) * this.door * (DOORW + 0.05);
  }
  // tekst voor de HUD of een vertrekscherm
  info() {
    const t = this.now(), ph = this.phaseAt(t), fmt = (s) => { s = ((s % 86400) + 86400) % 86400; return `${String(Math.floor(s / 3600)).padStart(2, '0')}:${String(Math.floor(s / 60) % 60).padStart(2, '0')}`; };
    const h = HYPER_HEADWAY, nextA = Math.ceil((t - 74) / h) * h + 74, nextB = Math.ceil((t - 74 - h / 2) / h) * h + 74 + h / 2;
    const st = { A: 'staat in Grand Central (deuren ' + (this.door > 0.5 ? 'open' : 'dicht') + ')', B: 'staat aan de luchthaven (deuren ' + (this.door > 0.5 ? 'open' : 'dicht') + ')', AB: `onderweg naar de luchthaven · ${Math.round(this.v * 3.6)} km/u`, BA: `onderweg naar Grand Central · ${Math.round(this.v * 3.6)} km/u` }[ph.state];
    return `🚄 Hyperloop (fictief toekomstconcept) · capsule ${st}\nVertrek Grand Central ${fmt(nextA)} · vertrek Luchthaven ${fmt(nextB)} · rit ${Math.round(this.rideT)} s over ${(this.len / 1000).toFixed(1)} km, top ${Math.round(this.vtop * 3.6)} km/u`;
  }
  dispose() { this.mesh.traverse(o => { o.geometry?.dispose(); }); this.mesh.removeFromParent(); this.hud?.remove(); this.screenTex?.dispose(); }
}
