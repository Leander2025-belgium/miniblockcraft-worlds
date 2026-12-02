// TERRANOVA 17.0 — referentietreinmodel Terranova Express (dienst TX op de hogesnelheidslijn van de Alpen):
// de trein rijdt in de dienstregeling, gebruikt de bestaande spoorfysica (zelf besturen: optrekken tot 100 km/u en
// remmen), de deuren schuiven open, de stroomafnemer bestaat, en de drie detailniveaus wisselen met de afstand.
// Schermafdrukken (SHOTS=map): de kop van dichtbij en de trein op het middenniveau.
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');
const THREE_PATH = process.env.THREE_PATH || path.join(__dirname, '../../node_modules/three/build/three.module.js');
const SHOTS = process.env.SHOTS;
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const p = await b.newPage({ viewport: { width: 960, height: 600 } });
  const errs = []; p.on('pageerror', e => errs.push(e.message));
  await p.route('**/three.module.js', r => r.fulfill({ body: fs.readFileSync(THREE_PATH), contentType: 'application/javascript' }));
  await p.route(/tile\.openstreetmap|nominatim|elevation|overpass/, r => r.abort());
  await p.goto('http://localhost:8765/#debug');
  await p.evaluate(() => localStorage.setItem('blokstad-settings', JSON.stringify({ quality: 'fast', view: 96, hour: 13, weather: 'clear', weatherSet: true, cycle: false, auto: false })));
  await p.reload();
  await p.click('[data-mode="fantasy"]').catch(() => {}); await p.evaluate(() => document.getElementById('btn-berg').click());
  await p.waitForFunction(() => { const g = window.blokGame && window.blokGame(); return g && g.tiled && g.alpRail && g.world.tileAt(g.player.pos.x, g.player.pos.z); }, null, { timeout: 240000 });
  const R = await p.evaluate(async () => {
    const g = window.blokGame(), Rl = g.alpRail, rail = await import('./js/rail.js'); g.running = false; cancelAnimationFrame(g.raf);
    const out = { ritten: rail.RUNS.filter(r => r.sv.id === 'TX').length };
    let off = 0; const rn = Date.now; Date.now = () => rn() + off;
    let tr = null;
    for (let i = 0; i < 600 && !tr; i++) {
      const a = (Rl.active || []).find(a => a.run.sv.id === 'TX' && a.t > 0 && a.v > 5);
      if (a) { const L = a.run.pr.L, s = a.run.pr.s0 + a.run.dir * a.x, q = L.at(s); g.player.pos.set(q.x + 15, q.y + 4, q.z + 15); Rl.update(0.05, 1); tr = Rl.trains.get(a.id); }
      else { off += 60000; Rl.update(0.05, 1); }
    }
    if (!tr) return { ...out, error: 'geen rijdende TX gevonden' };
    out.trein = tr.name; out.rijtuigen = tr.cars.map(c => c.d.type);
    out.fysica = rail.trainPhysics(tr);
    const head = tr.cars[0].shell, mid = tr.cars[2].shell;
    out.stroomafnemer = !!head.panto; out.deuren = mid.doors.length;
    // detailniveaus
    const pos = head.g.position.clone(), lv = (dx) => { g.player.pos.set(pos.x + dx, pos.y + 2, pos.z); Rl.update(0.01, 1); return tr.cars.map(c => c.shell.level); };
    out.niveaus = { op30m: lv(30), op300m: lv(300), op900m: lv(900) };
    // deuren open
    Rl.shells.setDoors(mid, 1); out.deurOpen = +Math.abs(mid.doors[0].position.z - mid.doors[0].userData.z).toFixed(2); Rl.shells.setDoors(mid, 0);
    { const frozen = rn() + off; Date.now = () => frozen; }
    window.__tx = { id: tr.id }; window.__rn = rn;
    return out;
  });
  if (SHOTS && R.trein) {
    fs.mkdirSync(SHOTS, { recursive: true });
    for (const [naam, dist, side] of [['tx17-kop', 16, 0.7], ['tx17-midden', 200, 0.5]]) {
      await p.evaluate(([dist, side]) => { const g = window.blokGame(), Rl = g.alpRail, tr = Rl.trains.get(window.__tx.id), h = tr.cars[0].shell.g;
        // camera voor de neus (lokaal +z), wat opzij; kijkrichting naar de punt
        h.updateMatrixWorld(true); const cam = h.position.clone().set(Math.sin(side) * dist, 2.5 + dist * 0.05, 13 + Math.cos(side) * dist).applyMatrix4(h.matrixWorld), tip = h.position.clone().set(0, 2.5, dist > 50 ? -20 : 8).applyMatrix4(h.matrixWorld);
        g.player.fly = true; g.player.pos.set(cam.x, cam.y - 1.6, cam.z);
        g.player.yaw = Math.atan2(cam.x - tip.x, cam.z - tip.z); g.player.pitch = -Math.atan2(cam.y - tip.y, Math.hypot(cam.x - tip.x, cam.z - tip.z));
        g.start(); for (const el of document.querySelectorAll('.ov')) el.hidden = true; }, [dist, side]);
      await p.waitForTimeout(6000);
      await p.screenshot({ path: path.join(SHOTS, naam + '.png') });
    }
  }
  if (R.trein) Object.assign(R, await p.evaluate(async () => {
    const g = window.blokGame(), Rl = g.alpRail, out = {}; g.running = false; cancelAnimationFrame(g.raf);
    // zelf rijden met de bestaande spoorfysica: van stilstand naar 100 km/u en weer stoppen
    const tr = Rl.trains.get(window.__tx.id); Rl.startDriving(tr, tr.cars.find(c => c.d.cab)); const pt = Rl.player; Rl.active = [];
    pt.v = 0; pt.brake = 0; pt.doors = false; g.curWeather = 'clear';
    g.keys.add('KeyW'); let t = 0; for (; t < 200 && pt.v < 27.8; t += 0.1) g.drive.update(0.1); g.keys.delete('KeyW');
    out.tot100 = +t.toFixed(1);
    const s0 = pt.s; pt.throttle = 0; let k = 0; for (; k < 2000 && pt.v > 0; k++) { pt.brake = 1; Rl.drivePhys(0.1); }
    out.remweg100 = Math.round(Math.abs(pt.s - s0)); out.stilNa = +(k / 10).toFixed(1);
    g.drive.exit();
    return out;
  }));
  console.log('tx17:', JSON.stringify(R));
  console.log('fouten:', errs.length ? errs.slice(0, 5).join(' | ') : 'geen');
  const n = R.niveaus || {};
  const ok = R.ritten > 0 && R.trein && R.rijtuigen && R.rijtuigen[0] === 'txCab' && R.fysica.aero < 0.7 && R.stroomafnemer && R.deuren >= 4 && R.deurOpen > 0.5
    && n.op30m.every(v => v === 0) && n.op300m.every(v => v === 1) && n.op900m.every(v => v === 2) && R.tot100 < 120 && R.remweg100 > 100 && R.remweg100 < 2500 && !errs.length;
  await b.close();
  console.log(ok ? 'tx17 geslaagd' : 'TX17 MISLUKT'); if (!ok) process.exit(1);
})();
