// TERRANOVA 18.1 — Munkbay Grand Central in het echte spel (Greenisland):
// - wereld laadt zonder JS- of shaderfouten; de perronhal staat er (eilandperron, spoor, overkapping)
// - lift: van de stationshal (GL) naar het perron (Y+1) en terug
// - treinen in het station staan op het spoor van hun dienst (zijdelings ≤ 0,6 m van de rijweg)
// - vertrekbord van Munkbay Central: ritten met een spoor 1–30
// - schermafdrukken: perron, luchtfoto (SHOTS=map)
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');
const THREE_PATH = process.env.THREE_PATH || path.join(__dirname, '../../node_modules/three/build/three.module.js');
const SHOTS = process.env.SHOTS || null;
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const p = await b.newPage({ viewport: { width: 960, height: 540 } });
  const errs = [];
  p.on('pageerror', e => errs.push('PAGE ' + e.message));
  p.on('console', m => { if (m.type() === 'error' && /Shader|WebGLProgram|TypeError|ReferenceError/i.test(m.text())) errs.push(m.text().slice(0, 300)); });
  await p.route('**/three.module.js', r => r.fulfill({ body: fs.readFileSync(THREE_PATH), contentType: 'application/javascript' }));
  await p.route(/tile\.openstreetmap|nominatim|elevation|overpass/, r => r.abort());
  // SITE_ROOT=<map>: serveer de bestanden rechtstreeks van schijf (geen server nodig)
  if (process.env.SITE_ROOT) await p.context().route('http://site.local/**', r => {
    let f = decodeURIComponent(new URL(r.request().url()).pathname); if (f.endsWith('/')) f += 'index.html';
    const fp = require('path').join(process.env.SITE_ROOT, f);
    if (!fs.existsSync(fp)) return r.fulfill({ status: 404, body: '' });
    r.fulfill({ body: fs.readFileSync(fp), contentType: ({ js: 'application/javascript', mjs: 'application/javascript', html: 'text/html', css: 'text/css', json: 'application/json', png: 'image/png', svg: 'image/svg+xml' })[fp.split('.').pop()] || 'application/octet-stream' });
  });
  await p.goto((process.env.SITE_ROOT ? 'http://site.local/' : process.env.BASE || 'http://localhost:8765/') + '#debug');
  await p.evaluate(() => localStorage.setItem('blokstad-settings', JSON.stringify({ quality: 'normal', shadows: true, view: 96, lod: 900, hour: 14, cycle: false, weather: 'clear', weatherSet: true })));
  await p.reload();
  await p.click('[data-mode="fantasy"]'); await p.click('#btn-gi-play');
  await p.waitForFunction(() => { const g = window.blokGame && window.blokGame(); return g && g.running; }, null, { timeout: 240000 });
  const GC = await p.evaluate(async () => { const m = await import('./js/greenisland-gc.js'); return { CX: m.CX, CZ: m.CZ, Y: m.Y, GL: m.GL, I8: m.ISLANDS[7] }; });
  const zMid = Math.floor(GC.CZ + (GC.I8.o0 + GC.I8.o1) / 2);
  await p.evaluate(([x, y, z]) => { const g = window.blokGame(); g.player.fly = true; g.player.pos.set(x, y, z); g.player.yaw = Math.PI / 2; g.player.pitch = 0; g.updateTiles?.(true); }, [GC.CX - 100.5, GC.Y + 2.05, zMid + 0.5]);
  for (let i = 0; i < 360; i++) { await p.waitForTimeout(500); if (await p.evaluate(() => { const g = window.blokGame(); return g.world.tileAt(g.player.pos.x, g.player.pos.z) && g.tiled.inFlight === 0 && g.queue.length < 4; })) break; }
  await p.waitForTimeout(6000);
  const R = await p.evaluate(async ([zMid]) => {
    const g = window.blokGame(), W = g.world, { B } = await import('./js/blocks.js'), M = await import('./js/greenisland-gc.js'), rail = await import('./js/rail.js'), out = {};
    out.perron = W.get(M.CX - 100, M.Y + 1, zMid) === B.TILE || W.get(M.CX - 100, M.Y + 1, zMid) === B.LINE_YELLOW;
    out.spoor = W.get(M.CX - 100, M.Y, Math.round(M.CZ + M.TRACKS[14].o)) === B.BALLAST;
    let roof = 0; for (let y = M.Y + 10; y < M.Y + 22; y++) if (W.get(M.CX - 100, y, zMid) === B.GLASS || W.get(M.CX - 100, y, zMid) === B.METAL) roof++; out.overkapping = roof > 0;
    // lift
    const lx = M.CX - 150; out.liftBlokken = [W.get(lx, M.GL, zMid) === B.ELEVATOR, W.get(lx, M.Y + 1, zMid) === B.ELEVATOR];
    const run0 = g.running; g.running = false; cancelAnimationFrame(g.raf);
    g.player.fly = false; g.player.pos.set(lx + 0.5, M.GL + 1.01, zMid + 0.5); g.player.vel.set(0, 0, 0); g.player.onGround = true; g.upWas = false;
    g.keys.add('Space'); g.updateMain(0.016); g.keys.delete('Space'); g.updateMain(0.016);
    out.liftOmhoog = Math.round(g.player.pos.y - (M.GL + 1.01));
    g.upWas = false; g.player.onGround = true; g.keys.add('ShiftLeft'); g.updateMain(0.016); g.keys.delete('ShiftLeft'); g.updateMain(0.016);
    out.liftOmlaag = Math.round(g.player.pos.y - (M.GL + 1.01));
    g.player.fly = true; g.player.pos.set(M.CX - 100.5, M.Y + 2.05, zMid + 0.5);
    if (run0) g.start();
    // treinen in het station
    const AR = g.alpRail; out.treinen = 0; out.opSpoor = 0; out.afwijkingMax = 0;
    if (AR) for (const tr of AR.trains.values()) {
      if (!tr.L || !M.isGCLine(tr.L) || !tr.cars.length) continue;
      const c = tr.cars[0], x = c.grp.position.x, z = c.grp.position.z; if (!M.inYard(x) || !M.inRegion(x, z)) continue;
      const k = M.trackFor(tr.sv, tr.L.id, tr.dir), Yd = M.yardIndex(rail.netInfo().LINES.filter(M.isGCLine));
      let best = 1e9; for (const r of Yd.routes) if (r.k === k) for (const q of r.pts) best = Math.min(best, Math.hypot(q[0] - x, q[1] - z));
      out.treinen++; if (best < 2.6) out.opSpoor++; out.afwijkingMax = Math.max(out.afwijkingMax, +best.toFixed(2));
    }
    const dep = rail.departures(M.STATION, rail.railClock(), 10); out.bord = dep.slice(0, 6).map(d => `${d.run.sv.name.split(' ')[0]}→${d.dest} spoor ${rail.platOf(d.run, M.STATION)}`);
    out.bordSporenGeldig = dep.every(d => { const k = rail.platOf(d.run, M.STATION); return k >= 1 && k <= 30; });
    return out;
  }, [zMid]);
  if (SHOTS) {
    fs.mkdirSync(SHOTS, { recursive: true });
    await p.addStyleTag({ content: '.ov{display:none!important}' });
    await p.waitForTimeout(3000); await p.screenshot({ path: path.join(SHOTS, 'gc-perron.png') });
    await p.evaluate(([x, y, z]) => { const g = window.blokGame(); g.player.pos.set(x, y, z); g.player.yaw = Math.PI / 2 + 0.5; g.player.pitch = -0.45; }, [GC.CX - 520, GC.Y + 120, GC.CZ - 330]);
    for (let i = 0; i < 120; i++) { await p.waitForTimeout(500); if (await p.evaluate(() => { const g = window.blokGame(); return g.tiled.inFlight === 0 && g.queue.length < 4; })) break; }
    await p.waitForTimeout(4000); await p.screenshot({ path: path.join(SHOTS, 'gc-lucht.png') });
  }
  console.log('gc181:', JSON.stringify(R));
  console.log('fouten:', errs.length ? errs.slice(0, 6).join(' | ') : 'geen');
  const ok = R.perron && R.spoor && R.overkapping && R.liftBlokken.every(Boolean) && R.liftOmhoog === 14 && R.liftOmlaag === 0 && R.bordSporenGeldig && R.opSpoor === R.treinen && !errs.length;
  console.log(ok ? 'gc181: alles in orde' : 'gc181: FOUT');
  await b.close();
  process.exit(ok ? 0 : 1);
})();
