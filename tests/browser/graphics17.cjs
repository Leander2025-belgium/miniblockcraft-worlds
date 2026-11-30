// TERRANOVA 17.0 — grafische engine: dezelfde vaste camera's per kwaliteitsniveau (Snel, Normaal, Scherp, Ultra,
// Cinematic), zelfde uur en weer. Per opname: schermafdruk (SHOTS=map) en gemeten frametijd van de echte spellus.
// Controleert ook dat de nabewerking alleen bij Ultra en Cinematic aan staat en dat er geen shaderfouten zijn.
// SwiftShader (geen GPU): de frametijden zijn alleen onderling te vergelijken.
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');
const THREE_PATH = process.env.THREE_PATH || path.join(__dirname, '../../node_modules/three/build/three.module.js');
const SHOTS = process.env.SHOTS, SAMPLE = +(process.env.SAMPLE || 4000);
const QUAL = (process.env.QUAL || 'fast,normal,ultra,cinematic').split(',');
const CAMS = [
  { id: 'plaza-toren', hour: 15, cam: [5184, 121.7, 5330, 5184, 240, 5184] },
  { id: 'stationshal', hour: 13, cam: [5184, 138.7, 5930, 5184, 148, 6016] },
  { id: 'hal-galerij', hour: 13, cam: [5121, 144.7, 6006, 5205, 140, 6026] },
  { id: 'galleria', hour: 13, cam: [5376, 121.7, 5600, 5440, 126, 5600] },
  { id: 'terras', hour: 13, cam: [5245.5, 144.7, 6000, 5245, 143, 6030] },
  { id: 'hal-nacht', hour: 21.5, cam: [5184, 138.7, 5930, 5184, 148, 6016] },
  { id: 'avond-toren', hour: 20, cam: [4300, 320, 5800, 5184, 620, 5184] },
].filter(c => !process.env.ONLY || process.env.ONLY.split(',').includes(c.id));
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const p = await b.newPage({ viewport: { width: 960, height: 540 } });
  const errs = []; p.on('pageerror', e => errs.push(e.message)); p.on('console', m => { if (m.type() === 'error' && /shader|WebGL|GLSL/i.test(m.text())) errs.push(m.text().slice(0, 300)); });
  await p.route('**/three.module.js', r => r.fulfill({ body: fs.readFileSync(THREE_PATH), contentType: 'application/javascript' }));
  await p.route(/tile\.openstreetmap|nominatim|overpass|elevation/, r => r.abort());
  await p.goto('http://localhost:8765/#debug');
  await p.evaluate(() => localStorage.setItem('blokstad-settings', JSON.stringify({ quality: 'normal', shadows: true, view: 128, lod: 1600, auto: false, fps: false, cycle: false, weather: 'clear', weatherSet: true, hour: 13 })));
  await p.reload();
  await p.evaluate(() => document.getElementById('btn-mega').click());
  await p.waitForFunction(() => { const g = window.blokGame && window.blokGame(); return g && g.running && g.mega; }, null, { timeout: 240000 });
  const R = { opnames: [] };
  for (const C of CAMS) {
    await p.evaluate(([c, hour]) => {
      const g = window.blokGame(), pl = g.player, [x, y, z, tx, ty, tz] = c, dx = tx - x, dz = tz - z;
      g.seat = null; pl.fly = true; pl.pos.set(x, y - 1.62, z); pl.vel.set(0, 0, 0); pl.yaw = Math.atan2(-dx, -dz); pl.pitch = Math.atan2(ty - y, Math.hypot(dx, dz));
      g.settings.hour = hour; g.settings.cycle = false; g.updateTiles(true); g.touch = true; g.setPaused?.(false);
      for (const el of document.querySelectorAll('.ov')) el.hidden = true;
    }, [C.cam, C.hour]);
    for (let i = 0; i < 960; i++) { if (await p.evaluate(() => { const g = window.blokGame(); return g.readyHere() && (!g.tiled || g.tiled.inFlight === 0) && g.queue.length < 4; })) break; await p.waitForTimeout(250); }
    for (const q of QUAL) {
      await p.evaluate((q) => { const g = window.blokGame(); g.settings.quality = q; g.applyQuality(); for (const el of document.querySelectorAll('.ov')) el.hidden = true; }, q);
      await p.waitForTimeout(1200);
      const m = await p.evaluate((ms) => new Promise(done => { const g = window.blokGame(), ft = []; let last = performance.now(); const end = last + ms;
        const step = () => { const now = performance.now(); ft.push(now - last); last = now; if (now < end || ft.length < 4) requestAnimationFrame(step); else { const s = ft.slice(1).sort((a, b) => a - b); done({ fx: g.matOpaque.uniforms.fx.value, post: g.postFx ? g.postFx.mode : null, postFrames: g.postFx ? g.postFx.stats.frames : 0, frames: s.length, mediaan_ms: Math.round(s[s.length >> 1]), p95_ms: Math.round(s[Math.floor(s.length * 0.95)]) }); } };
        requestAnimationFrame(() => { last = performance.now(); requestAnimationFrame(step); }); }), SAMPLE);
      if (SHOTS) await p.screenshot({ path: path.join(SHOTS, `g17-${C.id}-${q}.png`), timeout: 240000 });
      R.opnames.push({ cam: C.id, q, ...m });
    }
  }
  console.log('graphics17:', JSON.stringify(R));
  console.log('fouten:', errs.length ? errs.join(' | ') : 'geen');
  const ok = !errs.length && R.opnames.every(o => o.fx === ({ fast: 0, normal: 1, sharp: 2, ultra: 2, cinematic: 3 })[o.q] && (o.q === 'ultra' || o.q === 'cinematic' ? o.post === o.q && o.postFrames > 0 : o.post === null));
  await b.close();
  if (!ok) { console.error('GRAPHICS17 MISLUKT'); process.exit(1); }
  console.log('graphics17 geslaagd');
})();
