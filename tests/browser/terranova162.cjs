// TERRANOVA 16.2 — de open punten uit 16.1 in de echte game:
//  - treindienst: Intercity en Sprinter; elke trein rijdt naar het perronspoor van zijn eigen lijn (gepland spoor, of
//    bij bezetting een ander spoor van dezelfde lijn); 0 conflicten op perronsporen en in wisselstraten
//  - uitrijseinen: één per perronspoor (22 trein, 10 tram, 6 metro); een voertuig verlaat een perronspoor alleen bij groen
//  - Galleria: van ver alleen de schil (geen volledige verdiepingen), binnen worden de verdiepingen opgebouwd
//  - OV-kaart: de nieuwe lijnen (S1, M2, T5, hyperloop) staan erop; Grand Central toont vertrekken met spoornummer
//  - mobiel (MOBILE=1): zelfde wereld op een nagebootste telefoon (aanraakscherm, klein venster), fps en schermafdruk
const { chromium, devices } = require('playwright');
const fs = require('fs'), path = require('path');
const THREE_PATH = process.env.THREE_PATH || path.join(__dirname, '../../node_modules/three/build/three.module.js');
const SHOTS = process.env.SHOTS || path.join(__dirname, '../../docs/terranova-16.2'), MOBILE = !!process.env.MOBILE;
(async () => {
  fs.mkdirSync(SHOTS, { recursive: true });
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const ctx = MOBILE ? await b.newContext({ ...devices['Pixel 7'] }) : await b.newContext({ viewport: { width: 960, height: 540 } });
  const p = await ctx.newPage();
  const errs = []; p.on('pageerror', e => errs.push(e.message));
  await p.route('**/three.module.js', r => r.fulfill({ body: fs.readFileSync(THREE_PATH), contentType: 'application/javascript' }));
  await p.goto('http://localhost:8765/#debug');
  await p.evaluate(() => localStorage.setItem('blokstad-settings', JSON.stringify({ weather: 'clear', weatherSet: true, hour: 12, cycle: false, quality: 'fast', auto: false, view: 96, lod: 1200, bewoners: false })));
  await p.reload();
  await p.evaluate(() => document.getElementById('btn-mega').click());
  await p.waitForFunction(() => { const g = window.blokGame && window.blokGame(); return g && g.running && g.mega && g.traffic; }, null, { timeout: 300000 });
  await p.evaluate(() => { const g = window.blokGame(); g.showOverlay && g.showOverlay(null); g.setPaused && g.setPaused(false); });
  const R = {}, G = 120, RZ = 6016;
  const go = async (x, y, z, tx, ty, tz) => {
    await p.evaluate(([x, y, z, tx, ty, tz]) => { const g = window.blokGame(), pl = g.player; pl.fly = true; pl.pos.set(x, y, z); pl.vel.set(0, 0, 0); const dx = tx - x, dz = tz - z; pl.yaw = Math.atan2(-dx, -dz); pl.pitch = Math.atan2(ty - y, Math.hypot(dx, dz)); g.updateTiles(true); }, [x, y, z, tx, ty, tz]);
    for (let i = 0; i < 200; i++) { await p.waitForTimeout(500); if (await p.evaluate(() => { const g = window.blokGame(); return g.readyHere() && g.tiled.inFlight === 0 && g.queue.length < 4; })) break; }
    await p.waitForTimeout(2000);
  };
  const shot = (n) => p.screenshot({ path: path.join(SHOTS, (MOBILE ? 'mobiel-' : '') + n + '.png'), timeout: 240000 }).catch(() => {});
  if (MOBILE) {
    await go(5184, G + 1.7, 5360, 5184, G + 120, 5184);
    R.touch = await p.evaluate(() => ({ touch: 'ontouchstart' in window || navigator.maxTouchPoints > 0, w: innerWidth, h: innerHeight, knoppen: [...document.querySelectorAll('#touch button, .touch button, [id^=t-]')].filter(e => e.offsetParent).length }));
    R.fps = await p.evaluate(async () => { let n = 0; const t0 = performance.now(); await new Promise(res => { const f = () => { n++; if (performance.now() - t0 < 5000) requestAnimationFrame(f); else res(); }; requestAnimationFrame(f); }); return +(n / ((performance.now() - t0) / 1000)).toFixed(1); });
    await shot('toren');
    await go(5150, G + 17.2, RZ - 60, 5184, G + 22, RZ + 40); R.hud = await p.evaluate(() => document.getElementById('hud-place').textContent.slice(0, 80)); await shot('stationshal');
    const ok = R.touch.touch && R.fps > 0 && /Grand Central/.test(R.hud) && !errs.length;
    console.log(JSON.stringify(R)); console.log('alles goed:', ok); console.log('fouten:', errs.slice(0, 5).join(' | ') || 'geen');
    await b.close(); process.exit(ok ? 0 : 1);
  }
  // 1. seinen (bij het station, alle stationstegels geladen) en treindienst
  await go(5184, G + 40, RZ, 5184, G, RZ + 10);
  R.seinen = await p.evaluate(() => { const S = window.blokGame().traffic.gcSignalStates(); return { trein: S.filter(s => s.trk <= 22).length, tram: S.filter(s => s.trk > 100 && s.trk < 200).length, metro: S.filter(s => s.trk > 200).length }; });
  await go(4700, G + 40, RZ, 4900, G, RZ);
  R.dienst = await p.evaluate(async () => {
    window.__lineOf = (await import('./js/raillines.js')).lineOfTrack;
    const g = window.blokGame(), tr = g.traffic, out = { conflictSpoor: 0, conflictWissel: 0, verkeerdeLijn: 0, binnen: [], roodVertrek: 0, groenGezien: 0, lijnen: {} };
    for (let i = 0; i < 14; i++) tr.spawn('train', { x: 4250, z: 6016 }, false);
    for (let i = 0; i < 6; i++) tr.spawn('tram', { x: 5100, z: 5888 }, false);
    for (let i = 0; i < 6; i++) tr.spawn('metro', { x: 5376, z: 6016 }, false);
    const prev = new Map(), seenIn = new Set();
    for (let step = 0; step < 2100; step++) {
      if (step % 300 === 150) for (let i = 0; i < 6; i++) tr.spawn('train', { x: 4250, z: 6016 }, false);
      tr.update(0.2, { x: 4800, y: 130, z: 6016 }, 1, 12);
      const sig = new Map(); for (const s of tr.gcSignalStates()) sig.set(s.e, s.state);
      const on = new Map(), th = new Map();
      for (const a of tr.agents) {
        if (a.dead || !(a.kind === 'train' || a.kind === 'tram' || a.kind === 'metro')) continue;
        const e = a.route[0].e, pe = prev.get(a);
        if (pe && pe.e !== e && pe.e.trk && !pe.e.throat && e.throat && pe.sig === 'rood') out.roodVertrek++;
        if (pe && pe.sig === 'groen') out.groenGezien++;
        prev.set(a, { e, sig: sig.get(e) });
        if (e.trk && !e.throat) {
          const k = e.trk; if (on.has(k) && on.get(k) !== a) out.conflictSpoor++; on.set(k, a);
          if (a.kind === 'train' && k <= 22 && !seenIn.has(a)) { seenIn.add(a); out.binnen.push({ lijn: a.line, spoor: k, gepland: a.gcPlan }); out.lijnen[a.line] = (out.lijnen[a.line] || 0) + 1; if (window.__lineOf(k) !== a.line) out.verkeerdeLijn++; }
        }
        for (const id of new Set(a.route.filter(r => r.e.throat).map(r => r.e.throat))) { if (th.has(id) && th.get(id) !== a) out.conflictWissel++; th.set(id, a); }
      }
      if (step % 50 === 0) await new Promise(r => setTimeout(r, 0));
    }
    const S = tr.gcSigs || []; out.seinen = { trein: S.filter(s => s.trk <= 22).length, tram: S.filter(s => s.trk > 100 && s.trk < 200).length, metro: S.filter(s => s.trk > 200).length };
    out.stats = tr.gcStats; out.treinen = tr.agents.filter(a => !a.dead && a.kind === 'train').map(a => a.line + (a.gcWait ? ' wacht' : '')); return out;
  }).catch(async (e) => ({ fout: e.message }));
  await go(5050, G + 13, RZ - 83, 5110, G + 11, RZ - 79); await shot('perronsein');
  // 2. Galleria: van ver schil, binnen volledig
  const galState = () => p.evaluate(() => { const g = window.blokGame(); const ts = [...g.world.tiles.values()].filter(t => t.interior && t.tx >= 41 && t.tx <= 42 && t.tz >= 43 && t.tz <= 44); let shell = 0, full = 0; for (const c of g.chunks.values()) if (ts.includes(c.src)) { if (c.kind === 'shell') shell++; if (c.kind === 'full') full++; } return { tegels: ts.length, shell, full }; });
  await go(5200, G + 30, 5630, 5300, G + 15, 5630); R.galVer = await galState(); await shot('galleria-van-ver');
  await go(5262 + 60, G + 1.7, 5518 + 60, 5262 + 114, G + 12, 5518 + 140); R.galBinnen = await galState(); R.galHud = await p.evaluate(() => document.getElementById('hud-place').textContent.slice(0, 80)); await shot('galleria-binnen');
  // 3. OV-kaart
  await p.evaluate(() => window.blokGame().setPaused(true)); await p.click('#btn-ovmap'); await p.waitForTimeout(1500);
  R.kaart = await p.evaluate(() => { const c = document.getElementById('ovmap'); return [...new Set(c._S.items.filter(i => i.type === 'stop').map(i => i.line))]; });
  const bb = await p.locator('#ovmap').boundingBox(); const gcX = (4928 + 5344) / 2, clickAt = (x, z) => p.mouse.click(bb.x + x / 10240 * bb.width, bb.y + z / 10240 * bb.height);
  await clickAt(gcX, RZ); await p.waitForTimeout(800); R.kaartInfo = (await p.textContent('#ovmap-info')).trim().slice(0, 260); await shot('ovkaart');
  const D = R.dienst || {};
  const ok = !errs.length && !D.fout && D.conflictSpoor === 0 && D.conflictWissel === 0 && D.verkeerdeLijn === 0 && D.roodVertrek === 0 && D.binnen.length >= 3 && Object.keys(D.lijnen).length >= 2 && D.groenGezien > 0
    && R.seinen.trein === 22 && R.seinen.tram === 10 && R.seinen.metro === 6
    && R.galVer.tegels === 4 && R.galVer.shell > 0 && R.galVer.full === 0 && R.galBinnen.full > 0
    && ['IC', 'S1', 'M2', 'T5', 'Hyperloop'].every(l => R.kaart.includes(l)) && /spoor \d+/.test(R.kaartInfo);
  console.log(JSON.stringify(R)); console.log('alles goed:', ok); console.log('fouten:', errs.slice(0, 5).join(' | ') || 'geen');
  await b.close(); process.exit(ok ? 0 : 1);
})();
