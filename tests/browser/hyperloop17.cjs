// TERRANOVA 17.0 — hyperloop zoals een speler hem gebruikt. De speler begint op straat buiten de terminal, loopt met de
// gewone besturing (W ingedrukt, kijkrichting naar het volgende punt, echte botsingen) de trap op naar het perron, wacht
// tot de capsule er staat en de deuren open zijn, stapt door de echte deuropening naar binnen en neemt plaats (E).
// Hij rijdt mee naar de luchthaven, staat op, stapt door de deur uit, loopt de trap af naar de luchthaven en maakt
// daarna de terugreis. Nergens wordt de speler in de capsule gezet: posities worden alleen gelezen.
// Wachten op het perron mag de klok vooruitzetten (de speler staat dan stil); lopen en rijden gebeuren stap voor stap.
// Ook gecontroleerd: dichte capsulewanden houden de speler tegen, en zonder open deuren kom je niet binnen.
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');
const THREE_PATH = process.env.THREE_PATH || path.join(__dirname, '../../node_modules/three/build/three.module.js');
const SHOTS = process.env.SHOTS;
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const p = await b.newPage({ viewport: { width: 960, height: 600 } });
  const errs = []; p.on('pageerror', e => errs.push('PAGE ' + e.message));
  await p.route('**/three.module.js', r => r.fulfill({ body: fs.readFileSync(THREE_PATH), contentType: 'application/javascript' }));
  await p.route(/tile\.openstreetmap|nominatim|overpass|elevation-tiles/, r => r.abort());
  // 19.0: zonder aparte server (DISK=1): de bestanden rechtstreeks van schijf, zoals tools/shots-gir.cjs
  if (process.env.DISK) await p.route('http://localhost:8765/**', r => { let f = decodeURIComponent(new URL(r.request().url()).pathname); if (f.endsWith('/')) f += 'index.html'; const fp = f.endsWith('three.module.js') ? THREE_PATH : path.join(__dirname, '../..', f); if (!fs.existsSync(fp)) return r.fulfill({ status: 404, body: '' }); r.fulfill({ body: fs.readFileSync(fp), contentType: ({ html: 'text/html', js: 'application/javascript', json: 'application/json', css: 'text/css', png: 'image/png', svg: 'image/svg+xml' })[fp.split('.').pop()] || 'application/octet-stream' }); });
  await p.goto('http://localhost:8765/#debug');
  await p.evaluate(() => localStorage.setItem('blokstad-settings', JSON.stringify({ weather: 'clear', weatherSet: true, hour: 14, cycle: false, quality: 'fast', shadows: false, view: 64, auto: false })));
  await p.reload();
  await p.evaluate(() => document.getElementById('btn-mega').click());
  await p.waitForFunction(() => { const g = window.blokGame && window.blokGame(); return g && g.running && g.mega && g.mega.hyper; }, null, { timeout: 180000 });
  // eigen spellus: de test stapt de simulatie zelf (zelfde functies als de echte lus), zodat lopen niet van de fps afhangt
  await p.evaluate(() => {
    const g = window.blokGame(); g.running = false; cancelAnimationFrame(g.raf);
    window.__step = (n, dt = 1 / 30) => { for (let i = 0; i < n; i++) { g.clock = (g.clock || 0) + dt; g.updateMain(dt); g.mega.update(dt); g.placeCamera(); } };
    window.__load = () => { g.updateTiles(true); for (let i = 0; i < 40; i++) g.buildSome(); return g.readyHere(); };
  });
  const R = { fouten: [] };
  const settle = async (ms = 150000) => { const t0 = Date.now(); while (Date.now() - t0 < ms) { if (await p.evaluate(() => window.__load())) return Date.now() - t0; await p.waitForTimeout(300); } return -1; };
  const shot = async (name, look) => { if (!SHOTS) return; await p.evaluate((look) => { const g = window.blokGame(); window.__load(); g.tileStatus(); g.ui.loading.hidden = true; const ov = document.getElementById('ov-start'); if (ov) ov.hidden = true; const keep = [g.player.yaw, g.player.pitch]; if (look) { const q = g.player.pos, dx = look[0] - q.x, dz = look[2] - q.z; g.player.yaw = Math.atan2(-dx, -dz); g.player.pitch = Math.atan2(look[1] - q.y - 1.6, Math.hypot(dx, dz)); } g.updateTarget(); g.placeCamera(); g.render(); [g.player.yaw, g.player.pitch] = keep; }, look || null); await p.screenshot({ path: path.join(SHOTS, name + '.png'), timeout: 240000 }); };
  const pos = () => p.evaluate(() => { const g = window.blokGame(), q = g.player.pos, H = g.mega.hyper; return { x: +q.x.toFixed(2), y: +q.y.toFixed(2), z: +q.z.toFixed(2), state: H.state, door: +H.door.toFixed(2), binnen: H.insideCab(q), rit: H.riding(), zit: H.seated, hud: document.getElementById('hud-place')?.textContent || '' }; });
  // lopen naar (x, z) met de gewone besturing: kijkrichting naar het punt, W ingedrukt; geeft { ok, stappen, vast }
  const walkTo = async (x, z, max = 1500, tol = 0.35) => {
    let last = null, stuck = 0;
    for (let k = 0; k < max; k += 5) {
      const r = await p.evaluate(([x, z, tol]) => {
        const g = window.blokGame(), q = g.player.pos, dx = x - q.x, dz = z - q.z, d = Math.hypot(dx, dz);
        if (d < tol) { g.keys.delete('KeyW'); return { d, klaar: true }; }
        g.player.yaw = Math.atan2(-dx, -dz); g.player.pitch = 0; g.keys.add('KeyW');
        window.__step(d > 3 ? 15 : d > 1 ? 4 : 1); g.keys.delete('KeyW');
        return { d: Math.hypot(x - q.x, z - q.z), x: q.x, y: q.y, z: q.z };
      }, [x, z, tol]);
      if (r.klaar) return { ok: true, stappen: k };
      if (last && Math.abs(last - r.d) < 0.02) { stuck++; if (stuck > 25) return { ok: false, vast: r }; } else stuck = 0;
      last = r.d;
      if (k % 150 === 0) await p.evaluate(() => window.__load());
    }
    return { ok: false, tijd: true };
  };
  const route = async (naam, pts) => { for (const [x, z] of pts) { const r = await walkTo(x, z); if (!r.ok) { R.fouten.push(`${naam}: niet bij (${x}, ${z}) geraakt ${JSON.stringify(r)} ${JSON.stringify(await pos())}`); return false; } } return true; };
  // wachten (stilstaand) tot de capsule in terminal st staat met open deuren; de klok mag vooruit
  const waitDoors = (st) => p.evaluate((st) => {
    const g = window.blokGame(), H = g.mega.hyper;
    for (let i = 0; i < 40000; i++) {
      if (H.state === st && H.door > 0.99) return { ok: true, i };
      const ph = H.phaseAt(H.now()); if (ph.state !== st && i % 30 === 0) H.t0 += 2; // klok vooruit tot de capsule eraan komt
      window.__step(1, 1 / 10);
    }
    return { ok: false, state: H.state, door: H.door };
  }, st);
  const useE = () => p.evaluate(() => { const g = window.blokGame(); g.updateTarget(); const l = g.action && g.action.label; g.useAction(); return l; });
  const label = () => p.evaluate(() => { const g = window.blokGame(); g.updateTarget(); return g.action && g.action.label; });

  // ---- 1. start op straat, ten zuiden van terminal A, buiten het station ----
  const A = { x0: 5150, dock: 5200, o: 99 }, Bt = { x0: 8872, dock: 8932, o: 22 }, RZ = 6016, G = 120;
  await p.evaluate(([x, z]) => { const g = window.blokGame(); g.player.fly = false; g.player.pos.set(x, 140, z); g.player.vel.set(0, 0, 0); }, [5153.5, RZ + A.o + 14.5]);
  R.laad = await settle();
  await p.evaluate(() => { const g = window.blokGame(), q = g.player.pos; q.y = g.world.columnTop(Math.floor(q.x), Math.floor(q.z)) + 1.02; window.__step(10); });
  R.start = await pos();
  R.startBuiten = !/Hyperloop/.test(R.start.hud) && R.start.y < G + 2;
  await shot('hl17-1-straat');
  // ---- 2. de trap op naar het zuidperron, langs het perron tot voor de oostelijke deur ----
  const zA = RZ + A.o, doorXA = A.dock + 0.5 + 3.5;
  R.naarPerron = await route('naar perron A', [[5153.5, zA + 6], [5165.5, zA + 6], [5165.5, zA + 7.5], [doorXA, zA + 7.5], [doorXA, zA + 4.2]]);
  R.opPerron = await pos(); R.opPerronOk = R.opPerron.y > G + 9.5 && /Hyperloop/.test(R.opPerron.hud);
  // ---- 4. wachten tot de capsule er staat met open deuren, dan door de deuropening naar binnen ----
  R.wachtA = await waitDoors('A');
  // ---- 3. capsule staat er, maar met dichte deuren (alleen de spelerstap, de deuren blijven dicht) → je komt niet binnen ----
  R.dichtTest = await p.evaluate(() => { const g = window.blokGame(), H = g.mega.hyper; const d = H.door; H.door = 0; H.place(); const q = g.player.pos.clone(); const r = []; g.player.yaw = 0; g.keys.add('KeyW'); for (let i = 0; i < 90; i++) { g.clock += 1 / 30; g.updateMain(1 / 30); } g.keys.delete('KeyW'); const binnen = H.insideCab(g.player.pos); const stopZ = g.player.pos.z; H.door = d; H.place(); return { binnen, stopZ: +stopZ.toFixed(2), vanZ: +q.z.toFixed(2) }; });
  await p.evaluate(([x, z]) => { const g = window.blokGame(); g.keys.clear(); g.player.yaw = 0; }, [0, 0]);
  await walkTo(doorXA - 5, zA + 5.5); await shot('hl17-2-perron-deuren-open', [A.dock + 0.5, G + 11, zA + 0.5]); await walkTo(doorXA, zA + 4.2);
  R.instapLabel = await label();
  R.naarBinnen = await route('door de deur naar binnen', [[doorXA, zA + 1.9], [doorXA, zA + 0.5], [doorXA - 1.3, zA + 0.5]]);
  R.binnen = await pos();
  // ---- 5. plaats nemen (E), meerijden, camera's ----
  R.zitLabel = await label();
  R.gaZitten = await useE();
  R.zit = await pos();
  await shot('hl17-3-binnen', [A.dock - 6, G + 11.2, zA + 0.5]);
  const ride = (st) => p.evaluate((st) => {
    const g = window.blokGame(), H = g.mega.hyper; let maxOff = 0, uit = 0, n = 0, vmax = 0, cams = [], hud = '';
    for (let i = 0; i < 40000 && H.state !== st; i++) {
      window.__step(1, 1 / 20); n++;
      if (H.riding()) { vmax = Math.max(vmax, H.v); if (!H.insideCab(g.player.pos)) uit++; const l = H.localOf(g.player.pos); maxOff = Math.max(maxOff, Math.abs(l.z)); }
      if (H.riding() && n % 150 === 0 && cams.length < 4) { g.cycleCamera(); g.placeCamera(); cams.push(H.cam); hud = document.getElementById('hyper-hud')?.textContent || hud; }
      if (H.riding() && H.prog > 0.5 && !hud) hud = document.getElementById('hyper-hud')?.textContent;
    }
    while (H.cam !== 'passagier') g.cycleCamera();
    return { aangekomen: H.state === st, stappen: n, kmhMax: Math.round(vmax * 3.6), buitenCapsule: uit, maxDwars: +maxOff.toFixed(2), cams, hud, meegereden: H.events.meegereden };
  }, st);
  R.vertrek = await waitDoorsClose();
  async function waitDoorsClose() { return p.evaluate(() => { const g = window.blokGame(), H = g.mega.hyper; for (let i = 0; i < 40000 && !H.riding(); i++) { const ph = H.phaseAt(H.now()); if (ph.state === 'A' && ph.dwellLeft > 12 && i % 30 === 0) H.t0 += 2; window.__step(1, 1 / 10); } return { rijdt: H.riding(), state: H.state }; }); }
  if (SHOTS) { // halverwege de rit: buiten- en raamcamera (de omgeving eerst laten laden; de klok staat stil tijdens het laden)
    await p.evaluate(() => { const H = window.blokGame().mega.hyper; for (let i = 0; i < 40000 && H.prog < 0.3; i++) window.__step(1, 1 / 20); });
    await settle(60000);
    for (const c of ['buiten', 'raam', 'binnen']) { await p.evaluate((c) => { window.blokGame().mega.hyper.cam = c; }, c); await shot('hl17-rit-' + c); }
    await p.evaluate(() => { window.blokGame().mega.hyper.cam = 'passagier'; });
  }
  R.ritHeen = await ride('B');
  await shot('hl17-4-aankomst');
  // ---- 6. aankomst: deuren open, opstaan, uitstappen door de deur, trap af naar de luchthaven ----
  R.wachtB = await waitDoors('B');
  R.opstaan = await useE();
  await p.evaluate(() => window.__step(5));
  R.laadB = await settle();
  const zB = RZ + Bt.o, doorXB = Bt.dock + 0.5 + 3.5;
  R.uitstappen = await route('uitstappen B', [[doorXB - 1.2, zB + 0.5], [doorXB, zB + 0.5], [doorXB, zB + 2.4], [doorXB, zB + 4.2]]);
  R.uitgestapt = await pos();
  R.uitgestaptOk = !R.uitgestapt.binnen && R.uitgestapt.y > G + 9.5;
  R.naarLuchthaven = await route('trap af B', [[doorXB, zB + 7.5], [Bt.x0 + 14.5, zB + 7.5], [Bt.x0 + 14.5, zB + 6], [Bt.x0 + 2.5, zB + 6], [Bt.x0 + 2.5, zB + 12]]);
  R.luchthaven = await pos();
  R.luchthavenOk = R.luchthaven.y < G + 2 && /Luchthaven/i.test(R.luchthaven.hud);
  await shot('hl17-5-luchthaven');
  // ---- 7. terugreis: trap op, instappen met de knop (mobiel alternatief), meerijden naar Grand Central, uitstappen ----
  R.terugNaarPerron = await route('terug naar perron B', [[Bt.x0 + 2.5, zB + 6], [Bt.x0 + 14.5, zB + 6], [Bt.x0 + 14.5, zB + 7.5], [doorXB, zB + 7.5], [doorXB, zB + 4.2]]);
  R.wachtB2 = await waitDoors('B');
  R.knopLabel = await label();
  R.knop = await useE();
  await p.evaluate(() => window.__step(120));
  R.naKnop = await pos();
  R.vertrekB = await p.evaluate(() => { const g = window.blokGame(), H = g.mega.hyper; for (let i = 0; i < 40000 && !H.riding(); i++) { const ph = H.phaseAt(H.now()); if (ph.state === 'B' && ph.dwellLeft > 12 && i % 30 === 0) H.t0 += 2; window.__step(1, 1 / 10); } return { rijdt: H.riding(), state: H.state }; });
  R.ritTerug = await ride('A');
  R.wachtA2 = await waitDoors('A');
  R.laadA = await settle();
  R.uitA = await route('uitstappen A', [[doorXA - 1.2, zA + 0.5], [doorXA, zA + 0.5], [doorXA, zA + 2.4], [doorXA, zA + 4.2]]);
  R.terug = await pos();
  R.terugOk = !R.terug.binnen && R.terug.y > G + 9.5 && Math.abs(R.terug.x - doorXA) < 2;
  R.events = await p.evaluate(() => window.blokGame().mega.hyper.events);
  console.log('hyperloop17:', JSON.stringify(R));
  console.log('fouten:', errs.length ? errs.join(' | ') : 'geen');
  const ok = R.startBuiten && R.naarPerron && R.opPerronOk && !R.dichtTest.binnen && R.wachtA.ok && R.naarBinnen && R.binnen.binnen
    && R.gaZitten === 'Plaats nemen' && R.zit.zit && R.vertrek.rijdt && R.ritHeen.aangekomen && R.ritHeen.buitenCapsule === 0 && R.ritHeen.cams.length === 4
    && R.opstaan === 'Opstaan' && R.uitstappen && R.uitgestaptOk && R.naarLuchthaven && R.luchthavenOk
    && R.terugNaarPerron && R.knop === 'Instappen in de hyperloop' && R.naKnop.binnen && R.vertrekB.rijdt && R.ritTerug.aangekomen && R.ritTerug.buitenCapsule === 0
    && R.uitA && R.terugOk && R.events.meegereden >= 2 && !R.fouten.length && !errs.length;
  await b.close();
  if (!ok) { console.error('HYPERLOOP-TEST MISLUKT'); process.exit(1); }
  console.log('hyperloop17 geslaagd');
})();
