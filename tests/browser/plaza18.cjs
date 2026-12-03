// TERRANOVA 18.0 — hybride renderer in het echte spel (Megatower City): de realistische laag van Megatower Plaza
// - wordt gebouwd en alle shaders compileren (geen 'Shader Error' in de console);
// - verandert de wereldgegevens niet: de voxels van een pleintegel zijn na het meshen met verbergmasker identiek;
// - verbergt bij het meshen de vervangen voxels (aantal > 0) en zet ze terug;
// - botsing: lantaarnpaal en plantenbak zijn vast voor de speler, open plein niet;
// - is uit en weer aan te zetten via de instelling 'Realistische laag' (laag weg, voxels weer zichtbaar, en terug);
// - werpt schaduw (laag 1) en zit in de scène.
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');
const THREE_PATH = process.env.THREE_PATH || path.join(__dirname, '../../node_modules/three/build/three.module.js');
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const p = await b.newPage({ viewport: { width: 800, height: 450 } });
  const errs = [];
  p.on('pageerror', e => errs.push(e.message));
  p.on('console', m => { if (m.type() === 'error' && /Shader|WebGLProgram|realism/i.test(m.text())) errs.push(m.text().slice(0, 300)); });
  await p.route('**/three.module.js', r => r.fulfill({ body: fs.readFileSync(THREE_PATH), contentType: 'application/javascript' }));
  await p.route(/tile\.openstreetmap|nominatim|elevation|overpass/, r => r.abort());
  await p.goto((process.env.BASE || 'http://localhost:8765/') + '#debug');
  await p.evaluate(() => localStorage.setItem('blokstad-settings', JSON.stringify({ quality: 'normal', shadows: true, view: 64, lod: 700, hour: 13, weather: 'clear', weatherSet: true, cycle: false, auto: false })));
  await p.reload();
  await p.evaluate(() => document.getElementById('btn-mega').click());
  await p.waitForFunction(() => { const g = window.blokGame && window.blokGame(); return g && g.running && g.mega && g.mega.plaza; }, null, { timeout: 240000 });
  // naar het plein, wachten tot de tegels er zijn
  await p.evaluate(() => { const g = window.blokGame(), G = g.meta.ground; g.player.fly = true; g.player.pos.set(5150, G + 1.5, 5248); g.updateTiles?.(true); });
  await p.waitForFunction(() => { const g = window.blokGame(); return g.world.tileAt(5150, 5248) && g.world.tileAt(5184, 5034); }, null, { timeout: 240000, polling: 250 });
  await p.waitForTimeout(4000);
  const R = await p.evaluate(async () => {
    const g = window.blokGame(), G = g.meta.ground, PL = g.mega.plaza, out = {};
    const sum = (a) => { let h = 2166136261; for (let i = 0; i < a.length; i++) h = Math.imul(h ^ a[i], 16777619); return h >>> 0; };
    out.stats = PL.stats; out.bomen = PL.P.trees.length; out.lantaarns = PL.P.lamps.length;
    let inScene = false; g.scene.traverse((o) => { if (o === PL.group) inScene = true; }); out.inScene = inScene;
    let shadowCasters = 0; PL.group.traverse((o) => { if (o.isMesh && o.layers.isEnabled(1)) shadowCasters++; }); out.schaduwwerpers = shadowCasters;
    // een pleintegel: voxels vóór en na opnieuw meshen met masker
    const src = [...g.world.tiles.values()].find((t) => t.ox === 39 * 128 && t.oz === 40 * 128);
    out.tegel = !!src;
    if (src) {
      const before = sum(src.w.vox);
      out.verborgen = g.realHide(src, 64, 64, 80, 80).length;
      let n = 0; for (let cz = 0; cz < src.w.nc; cz++) for (let cx = 0; cx < src.w.nc; cx++) { g.buildChunk(src, cx, cz); n++; }
      out.gemesht = n; out.voxOngewijzigd = sum(src.w.vox) === before;
    }
    // botsing
    const l = PL.P.lamps[0], pl = PL.P.planters[0];
    out.botsLantaarn = g.solid(Math.floor(l.x), G + 2, Math.floor(l.z));
    out.botsPlantenbak = g.solid(pl.x0 + 1, G, pl.z0);
    out.vrijPlein = !g.solid(5184, G + 1, 5100);
    // uit en weer aan
    const el = document.getElementById('set-realism');
    out.instelling = !!el;
    g.mega.setRealism(false); out.uit = !g.mega.plaza && !g.realHide;
    g.mega.setRealism(true); out.aan = !!g.mega.plaza && !!g.realHide;
    // render een paar beelden (shaders compileren) bij dag en nacht
    for (const h of [13, 22]) { g.settings.hour = h; for (let i = 0; i < 3; i++) await new Promise((r) => requestAnimationFrame(() => r())); }
    out.lampenInShader = g.mega.plaza.lampNU.value;
    return out;
  });
  const fails = [];
  const ok = (c, m) => { if (!c) fails.push(m); };
  ok(R.inScene, 'laag niet in de scène');
  ok(R.bomen >= 150 && R.lantaarns >= 40, 'te weinig bomen of lantaarns');
  ok(R.schaduwwerpers >= 4, 'te weinig schaduwwerpers');
  ok(R.tegel && R.verborgen > 0, 'geen verborgen voxels op de pleintegel');
  ok(R.voxOngewijzigd, 'wereldgegevens veranderd na meshen met masker');
  ok(R.botsLantaarn && R.botsPlantenbak && R.vrijPlein, 'botsing klopt niet');
  ok(R.instelling && R.uit && R.aan, 'aan/uit via instelling werkt niet');
  ok(R.lampenInShader > 0, 'geen lantaarns in de shader');
  ok(!errs.length, 'fouten: ' + errs.join(' | '));
  console.log(JSON.stringify(R));
  console.log(fails.length ? 'FOUTEN:\n- ' + fails.join('\n- ') : 'alles goed');
  await b.close();
  process.exit(fails.length ? 1 : 0);
})();
