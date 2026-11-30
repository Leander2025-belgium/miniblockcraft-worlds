// Samen spelen (proef) — client voor de optionele multiplayerserver (server/mp-server.mjs), TERRANOVA 16 fase 9.
//
// Alleen actief als de speler het zelf start (pauzemenu → "👥 Samen spelen (proef)") met het adres van een server.
// Zonder server verandert er niets: de game blijft volledig offline en zonder account werken.
//
// Wat gesynchroniseerd wordt: posities (± 10 per seconde, vloeiend tussen twee berichten), het uiterlijk, bouwacties
// (via js/build.js: de server bevestigt en nummert ze; alle spelers passen ze in dezelfde volgorde toe), chat en
// "samen bekijken" (een voertuig delen). Bouwacties van anderen komen niet in je eigen ongedaan-maak-geschiedenis.
// Kamer = de wereld die je speelt: wie dezelfde wereld opent, ziet elkaar.
import * as THREE from 'three';
import { Avatar, DEFAULT_LOOK } from './avatar.js';

const SEND_EVERY = 0.1;

export class Multiplayer {
  constructor(game, { url, name, token, room, buildToken }) {
    this.g = game; this.url = url; this.name = name; this.token = token || ''; this.buildToken = buildToken || ''; this.room = room; this.retries = 0; this.closing = false; this.role = null;
    this.vehGroup = new THREE.Group(); game.scene.add(this.vehGroup);
    this.others = new Map(); this.chat = []; this.status = 'verbinden'; this.t = 0; this.sent = null; this.applying = false;
    this.stats = { verzonden: 0, ontvangen: 0, gebouwd: 0, ontvangenBouw: 0, geweigerd: 0 };
    this.labels = new THREE.Group(); game.scene.add(this.labels);
  }
  connect() {
    return new Promise((resolve) => {
      let ws; try { ws = new WebSocket(this.url); } catch (e) { this.status = 'mislukt: ' + e.message; return resolve(false); }
      this.ws = ws;
      const tm = setTimeout(() => { if (this.status === 'verbinden') { this.status = 'geen antwoord van de server'; try { ws.close(); } catch { /* */ } resolve(false); } }, 8000);
      ws.onopen = () => {
        const p = this.g.player;
        this.send({ t: 'hello', name: this.name, room: this.room, token: this.token || undefined, buildToken: this.buildToken || undefined, look: this.g.settings.look || DEFAULT_LOOK, pos: { x: p.pos.x, y: p.pos.y, z: p.pos.z, yaw: p.yaw } });
      };
      ws.onmessage = (e) => { let m; try { m = JSON.parse(e.data); } catch { return; } this.stats.ontvangen++; this.onMessage(m, () => { clearTimeout(tm); resolve(true); }); };
      ws.onclose = (e) => {
        clearTimeout(tm); const wasUp = this.status === 'verbonden'; if (this.status === 'verbinden') resolve(false);
        this.cleanup();
        // TERRANOVA 17.0: verbindingsherstel — opnieuw verbinden met oplopende wachttijd (1, 2, 4 … 30 s), behalve als de
        // speler zelf stopt of de server ons weigert (code 1008); de bouwacties komen bij het opnieuw aanmelden opnieuw mee
        if (!this.closing && e.code !== 1008 && (wasUp || this.retries > 0) && this.retries < 8) {
          const wait = Math.min(30, 2 ** this.retries); this.retries++; this.status = `opnieuw verbinden over ${wait} s (poging ${this.retries})`;
          this.g.toast?.(`👥 Verbinding weg · opnieuw verbinden over ${wait} s`); this.retryTimer = setTimeout(() => { this.status = 'verbinden'; this.connect(); }, wait * 1000);
        } else { this.status = 'verbroken' + (e.reason ? ': ' + e.reason : ''); if (!this.closing) this.g.toast?.('👥 Verbinding met de server verbroken'); }
      };
      ws.onerror = () => { if (this.status === 'verbinden') this.status = 'kan niet verbinden met ' + this.url; };
    });
  }
  send(m) { if (this.ws && this.ws.readyState === 1) { this.ws.send(JSON.stringify(m)); this.stats.verzonden++; } }
  onMessage(m, ok) {
    if (m.t === 'welcome') {
      this.id = m.id; this.myName = m.name; this.status = 'verbonden'; this.role = m.role || 'bouwer'; const again = this.retries > 0; this.retries = 0;
      for (const p of m.players) this.addOther(p);
      this.applyEdits(m.edits);
      this.g.toast?.(`👥 ${again ? 'Opnieuw verbonden' : 'Verbonden'} als ${m.name}${this.role === 'kijker' ? ' (alleen kijken)' : ''} · ${m.players.length} andere speler${m.players.length === 1 ? '' : 's'}`);
      ok();
    } else if (m.t === 'join') { this.addOther(m.player); this.say(`${m.player.name} doet mee`); }
    else if (m.t === 'leave') { const o = this.others.get(m.id); if (o) { this.say(`${o.name} is weg`); o.av.dispose(); o.label?.removeFromParent(); this.others.delete(m.id); } }
    else if (m.t === 'pos') { const o = this.others.get(m.id); if (o) { o.from = { ...o.cur }; o.to = m; o.k = 0; o.fly = m.fly; o.veh = m.veh || null; } }
    else if (m.t === 'build') { this.stats.ontvangenBouw++; if (m.id !== this.id) this.applyEdits([[m.x, m.y, m.z, m.b]]); }
    else if (m.t === 'chat') this.say(`${m.name}: ${m.text}`, true);
    else if (m.t === 'look') { this.lastLook = m; this.say(`👀 ${m.name} bekijkt ${m.what}`); }
    else if (m.t === 'reject') { this.stats.geweigerd++; this.lastReject = m; if (m.what === 'build' || m.what === 'hello') this.g.toast?.(`👥 Geweigerd door de server: ${m.why}`); }
    else if (m.t === 'correct') { this.g.player.pos.set(m.x, m.y, m.z); }
  }
  say(text, chat) { this.chat.push({ text, chat: !!chat, t: Date.now() }); if (this.chat.length > 50) this.chat.shift(); this.g.toast?.('👥 ' + text); }
  addOther(p) {
    if (this.others.has(p.id)) return;
    const av = new Avatar(this.g.scene, { ...DEFAULT_LOOK, ...(p.look || {}) });
    const pos = p.pos || { x: 0, y: -999, z: 0, yaw: 0 };
    const o = { id: p.id, name: p.name, av, cur: { ...pos }, from: { ...pos }, to: { ...pos }, k: 1, fly: false };
    o.label = makeLabel(p.name); this.labels.add(o.label);
    this.others.set(p.id, o);
  }
  // bouwacties van de server toepassen (niet in de eigen geschiedenis, niet terugsturen)
  applyEdits(list) {
    if (!list || !list.length) return;
    const w = this.g.world, B = this.g.builder; this.applying = true;
    let x0 = 1e9, z0 = 1e9, x1 = -1e9, z1 = -1e9;
    try {
      for (const [x, y, z, b] of list) { if (w.get(x, y, z) === b) continue; w.set(x, y, z, b); x0 = Math.min(x0, x); x1 = Math.max(x1, x); z0 = Math.min(z0, z); z1 = Math.max(z1, z); }
      if (x0 <= x1) B.remesh(x0, z0, x1, z1, list.length > 4000);
    } finally { this.applying = false; }
  }
  // door js/build.js aangeroepen bij elke eigen bouwactie
  localEdit(x, y, z, b) { if (this.applying || this.status !== 'verbonden' || this.role === 'kijker') return; this.send({ t: 'build', x, y, z, b }); this.stats.gebouwd++; }
  sendChat(text) { this.send({ t: 'chat', text }); }
  shareLook(what, x, z) { this.send({ t: 'look', what, x, z }); }
  update(dt, light = 1) {
    if (this.status !== 'verbonden') return;
    const p = this.g.player;
    this.t += dt;
    if (this.t >= SEND_EVERY) {
      this.t = 0;
      const s = this.sent, moved = !s || Math.abs(s.x - p.pos.x) > 0.02 || Math.abs(s.y - p.pos.y) > 0.02 || Math.abs(s.z - p.pos.z) > 0.02 || Math.abs(s.yaw - p.yaw) > 0.02;
      const veh = this.myVehicle(), vk = veh ? veh.kind + Math.round(veh.x) + ',' + Math.round(veh.z) + ',' + veh.yaw.toFixed(2) : '';
      if (moved || vk !== this.sentVeh) { this.sentVeh = vk; this.sent = { x: p.pos.x, y: p.pos.y, z: p.pos.z, yaw: p.yaw }; this.send({ t: 'pos', ...this.sent, pitch: p.pitch, fly: !!p.fly, ...(veh ? { veh } : {}) }); }
    }
    // anderen vloeiend tussen de laatste twee posities (± 100 ms achter)
    for (const o of this.others.values()) {
      o.k = Math.min(1, o.k + dt / SEND_EVERY);
      const a = o.from, b = o.to, k = o.k;
      const prev = { ...o.cur };
      o.cur = { x: a.x + (b.x - a.x) * k, y: a.y + (b.y - a.y) * k, z: a.z + (b.z - a.z) * k, yaw: b.yaw, pitch: b.pitch || 0 };
      const sp = Math.hypot(o.cur.x - prev.x, o.cur.z - prev.z) / Math.max(dt, 1e-3);
      const fake = { pos: o.cur, yaw: o.cur.yaw, pitch: o.cur.pitch };
      const near = Math.hypot(o.cur.x - p.pos.x, o.cur.z - p.pos.z) < 400;
      o.av.update(dt, fake, { speed: sp, onGround: !o.fly, inWater: false, fly: o.fly, vy: 0 }, light, near);
      o.label.visible = near; o.label.position.set(o.cur.x, o.cur.y + 2.3, o.cur.z);
      this.showVehicle(o, near);
    }
  }
  close() { this.closing = true; clearTimeout(this.retryTimer); try { this.ws?.close(1000, 'speler stopt'); } catch { /* */ } this.cleanup(); this.status = 'gestopt'; }
  cleanup() { for (const o of this.others.values()) o.av.dispose(); this.others.clear(); this.labels.clear(); this.vehGroup.clear(); }
  // TERRANOVA 17.0: in welk voertuig zit ik? (soort, plaats, richting en lengte, voor de andere spelers)
  myVehicle() {
    const g = this.g, d = g.drive, H = g.mega && g.mega.hyper;
    if (H && (H.riding() || H.seated)) { const q = H.posAt(H.s); return { kind: 'hyperloop', x: q.x, y: q.y, z: q.z, yaw: q.yaw, L: 14 }; }
    if (!d) return null;
    if (d.pl && d.pl.pos) return { kind: 'plane', x: d.pl.pos.x, y: d.pl.pos.y, z: d.pl.pos.z, yaw: d.pl.yaw || 0, L: 30 };
    const a = d.car || d.a; if (!a) return null;
    const kind = d.bus ? 'bus' : d.car ? 'car' : ({ train: 'train', tram: 'tram', metro: 'metro', ship: 'ship' }[a.kind] || 'car');
    const pos = a.pos || (a.mesh && a.mesh.position) || g.player.pos;
    return { kind, x: pos.x, y: pos.y, z: pos.z, yaw: a.yaw ?? (a.mesh ? a.mesh.rotation.y : g.player.yaw), L: a.L || (kind === 'car' ? 4.5 : 12) };
  }
  // voertuig van een andere speler: eenvoudige gekleurde vorm op de doorgegeven plaats (vloeiend, alleen dichtbij)
  showVehicle(o, near) {
    const v = o.veh;
    if (!v || !near) { if (o.vehMesh) o.vehMesh.visible = false; return; }
    const C = { car: 0xd0d4da, bus: 0xe6c329, tram: 0xc8102e, train: 0xf2f2f2, metro: 0x0065ae, ship: 0xffffff, plane: 0xf4f6fa, hyperloop: 0xe9eef3 }, H = { car: 1.5, bus: 3.1, tram: 3.3, train: 4.2, metro: 3.6, ship: 8, plane: 4, hyperloop: 2.7 }, W = { car: 1.9, bus: 2.55, tram: 2.4, train: 2.9, metro: 2.8, ship: 12, plane: 4, hyperloop: 2.6 };
    if (!o.vehMesh || o.vehKind !== v.kind + v.L) {
      if (o.vehMesh) o.vehMesh.removeFromParent();
      const m = new THREE.Mesh(new THREE.BoxGeometry(v.L, H[v.kind] || 2, W[v.kind] || 2), new THREE.MeshBasicMaterial({ color: C[v.kind] || 0xcccccc, transparent: true, opacity: 0.85 }));
      m.geometry.translate(0, (H[v.kind] || 2) / 2, 0); this.vehGroup.add(m); o.vehMesh = m; o.vehKind = v.kind + v.L;
    }
    const m = o.vehMesh; m.visible = true;
    if (!o.vehCur) o.vehCur = { x: v.x, y: v.y, z: v.z };
    const k = Math.min(1, 0.25); o.vehCur.x += (v.x - o.vehCur.x) * k; o.vehCur.y += (v.y - o.vehCur.y) * k; o.vehCur.z += (v.z - o.vehCur.z) * k;
    m.position.set(o.vehCur.x, o.vehCur.y, o.vehCur.z); m.rotation.y = v.yaw + (v.kind === 'plane' || v.kind === 'car' || v.kind === 'bus' ? Math.PI / 2 : 0);
  }
}

// naamkaartje boven het hoofd (sprite met canvas-tekst)
function makeLabel(text) {
  const c = document.createElement('canvas'); c.width = 256; c.height = 64;
  const x = c.getContext('2d'); x.fillStyle = 'rgba(6,40,30,.78)'; x.beginPath(); x.roundRect?.(4, 8, 248, 48, 14); x.fill();
  x.fillStyle = '#d1fae5'; x.font = 'bold 30px system-ui, sans-serif'; x.textAlign = 'center'; x.textBaseline = 'middle'; x.fillText(text, 128, 33);
  const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: new THREE.CanvasTexture(c), depthTest: true, transparent: true }));
  s.scale.set(2.2, 0.55, 1); s.renderOrder = 7; return s;
}
