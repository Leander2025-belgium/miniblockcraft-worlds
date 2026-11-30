// TERRANOVA 17.0 — nieuwe geluiden, gemeten met een AnalyserNode achter de mixer (echt hoorbaar signaal):
// gemurmel in de stationshal (volume van de laag zelf: luider op het middaguur dan 's nachts, uit op straat), zoem in de rijdende
// hyperloop (stijgt met de snelheid), omroepgong vóór een omroep, deurwaarschuwing, vliegtuig aan de luchthaven.
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');
const THREE_PATH = process.env.THREE_PATH || path.join(__dirname, '../../node_modules/three/build/three.module.js');
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--autoplay-policy=no-user-gesture-required'] });
  const p = await b.newPage({ viewport: { width: 800, height: 500 } });
  const errs = []; p.on('pageerror', e => errs.push(e.message));
  await p.route('**/three.module.js', r => r.fulfill({ body: fs.readFileSync(THREE_PATH), contentType: 'application/javascript' }));
  await p.goto('http://localhost:8765/#debug');
  await p.evaluate(() => localStorage.setItem('blokstad-settings', JSON.stringify({ weather: 'clear', weatherSet: true, hour: 12.8, cycle: false, quality: 'fast', auto: false, view: 64 })));
  await p.reload();
  await p.evaluate(() => document.getElementById('btn-mega').click());
  await p.waitForFunction(() => { const g = window.blokGame && window.blokGame(); return g && g.running && g.mega && g.mega.hyper; }, null, { timeout: 180000 });
  await p.keyboard.press('KeyQ');
  await p.waitForFunction(() => { const g = window.blokGame(); return g.sounds; }, null, { timeout: 60000 });
  const R = await p.evaluate(async () => {
    const g = window.blokGame(), S = await import('./js/sound.js'), a = S.audioCtx(), s = g.sounds; g.setPaused(true);
    const meter = (busName) => { const an = a.createAnalyser(); an.fftSize = 2048; S.bus(busName).connect(an); return () => { const d = new Float32Array(an.fftSize); an.getFloatTimeDomainData(d); let q = 0; for (const v of d) q += v * v; return Math.sqrt(q / d.length); }; };
    const omg = meter('omgeving'), vrt = meter('voertuigen'), eff = meter('effecten');
    const wait = (ms) => new Promise(r => setTimeout(r, ms));
    const run = async (place, hour, ms, m) => { g.ui.place.textContent = place; let max = 0; for (let t = 0; t < ms; t += 50) { s.update(0.05, { weather: 'clear', under: false, hour, snowCover: 0, vehicles: 99, height: 17, muted: false }); g.ui.place.textContent = place; await wait(50); max = Math.max(max, m()); } return { rms: +max.toFixed(5), murmel: +(s.loops.murmur ? s.loops.murmur.gn.gain.value : 0).toFixed(4) }; };
    const out = {};
    out.halMiddag = await run('🚉 Megatower Grand Central · stationshal (niveau +1)', 12.8, 1500, omg);
    out.halNacht = await run('🚉 Megatower Grand Central · stationshal (niveau +1)', 3, 2500, omg);
    out.straat = await run('Oude Markt', 12.8, 2500, omg);
    // hyperloop: in de capsule (via de echte toestand van de capsule), stil en rijdend
    const H = g.mega.hyper, q = H.posAt(H.s); g.player.pos.set(q.x, q.y + 0.02, q.z); H.seat = 0;
    H.v = 0; out.capsuleStil = await run('🚄 Hyperloop', 12.8, 1500, vrt);
    H.v = 70; out.capsuleRijdt = await run('🚄 Hyperloop', 12.8, 1500, vrt); H.seat = -1;
    const c0 = s.events.omroep; s.chime(); let m = 0; for (let i = 0; i < 20; i++) { await wait(40); m = Math.max(m, eff()); } out.gong = { events: s.events.omroep - c0, signaal: +m.toFixed(5) };
    const d0 = s.events.deur; s.doorWarn(); out.deur = s.events.deur - d0;
    s.tJet = 0; await run('Luchthaven · kijkrichting N', 12.8, 300, omg); out.vliegtuig = s.events.vliegtuig;
    return out;
  });
  console.log('geluid17:', JSON.stringify(R));
  console.log('fouten:', errs.length ? errs.join(' | ') : 'geen');
  const ok = R.halMiddag.murmel > 0.02 && R.halMiddag.murmel > R.halNacht.murmel * 1.5 && R.straat.murmel < 0.005 && R.capsuleRijdt.rms > R.capsuleStil.rms * 1.2 && R.capsuleStil.rms > 0
    && R.gong.events === 1 && R.gong.signaal > 0.005 && R.deur === 1 && R.vliegtuig >= 1 && !errs.length;
  await b.close();
  console.log(ok ? 'geluid17 geslaagd' : 'GELUID17 MISLUKT'); if (!ok) process.exit(1);
})();
