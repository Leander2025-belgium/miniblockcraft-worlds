// 18.1: voor/na-screenshots Greenisland Mega Revolution. Gebruik: node tools/shots-gir.cjs <root> <uitmap> [wacht-ms]
// Optioneel: [views.json] = [[naam, x, y, z, yaw, pitch], ...] en SHOT_SETTINGS (json) voor de instellingen.
// Serveert <root> rechtstreeks van schijf via page.route (geen aparte server nodig). SwiftShader = software-rendering.
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');
const THREE_PATH = path.join(__dirname, '../node_modules/three/build/three.module.js');
const [root, out, wait, viewsFile] = process.argv.slice(2);
const PI = Math.PI;
const VIEWS = [
  ['01-gc-perron', 130500, 69.6, 27440, PI, -0.08],
  ['02-gc-lucht', 130500, 300, 26750, PI, -0.42],
  ['03-busstation', 130300, 56.6, 27420, PI, -0.05],
  ['04-tramstation', 130690, 56.6, 27420, PI, -0.05],
  ['05-metrohal', 130500, 50.6, 27420, PI, -0.05],
  ['06-mega-mall', 129800, 170, 27700, PI, -0.55],
  ['07-promenade-marina', 136500, 45, 29950, PI, -0.3],
  ['08-baaihotels', 136400, 120, 29500, 2.5, -0.22],
];
if (viewsFile) VIEWS.splice(0, VIEWS.length, ...JSON.parse(fs.readFileSync(viewsFile, 'utf8')));
const SETTINGS = process.env.SHOT_SETTINGS ? JSON.parse(process.env.SHOT_SETTINGS) : { view: 160, lod: 1200, hour: 13, quality: 'normal', weather: 'clear', weatherSet: true };
const TYPES = { js: 'application/javascript', mjs: 'application/javascript', html: 'text/html', css: 'text/css', json: 'application/json', png: 'image/png', svg: 'image/svg+xml', wasm: 'application/wasm' };
(async () => {
  fs.mkdirSync(out, { recursive: true });
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const ctx = await b.newContext({ viewport: { width: 960, height: 540 }, deviceScaleFactor: 1 }); const p = await ctx.newPage();
  const errs = []; p.on('pageerror', e => errs.push(e.message)); p.on('console', m => { if (m.type() === 'error' && errs.length < 8) errs.push('console: ' + m.text().slice(0, 300)); });
  await ctx.route(/tile\.openstreetmap|nominatim|elevation|overpass/, r => r.abort());
  await ctx.route('**/three.module.js', r => r.fulfill({ body: fs.readFileSync(THREE_PATH), contentType: 'application/javascript' }));
  await ctx.route('http://site.local/**', r => {
    let f = decodeURIComponent(new URL(r.request().url()).pathname); if (f.endsWith('/')) f += 'index.html';
    const fp = f.endsWith('three.module.js') ? THREE_PATH : path.join(root, f);
    if (!fs.existsSync(fp)) return r.fulfill({ status: 404, body: '' });
    r.fulfill({ body: fs.readFileSync(fp), contentType: TYPES[fp.split('.').pop()] || 'application/octet-stream' });
  });
  if (process.env.SHOT_INIT) await p.addInitScript(process.env.SHOT_INIT);
  await p.goto('http://site.local/#debug');
  await p.evaluate((S) => localStorage.setItem('blokstad-settings', JSON.stringify(S)), SETTINGS);
  await p.reload();
  // 19.0: SHOT_WORLD=mega → Megatower City in plaats van Greenisland
  if (process.env.SHOT_WORLD === 'mega') await p.evaluate(() => document.getElementById('btn-mega').click());
  else { await p.click('[data-mode="fantasy"]'); await p.click('#btn-gi-play'); }
  await p.waitForFunction(() => { const g = window.blokGame && window.blokGame(); return g && g.tiled && g.world.tileAt(g.player.pos.x, g.player.pos.z); }, null, { timeout: 180000 });
  for (const [name, x, y, z, yaw, pitch] of VIEWS) {
    await p.evaluate(([x, y, z, yaw, pitch]) => { const g = window.blokGame(), pl = g.player; pl.fly = true; pl.pos.set(x, y, z); pl.yaw = yaw; pl.pitch = pitch; g.tiled.aheadKey = null; g.updateTiles(true); g.touch = true; g.paused = false; document.querySelectorAll('.overlay, #overlay, #click-to-play, .modal').forEach(e => e.style.display = 'none'); }, [x, y, z, yaw, pitch]);
    await p.waitForTimeout(5000);
    await p.waitForFunction(() => { const g = window.blokGame(); return g.queue.length < 40; }, null, { timeout: +(wait || 150000), polling: 2000 }).catch(() => console.log(name, 'laden niet volledig'));
    await p.evaluate(([x, y, z]) => { const pl = window.blokGame().player; pl.pos.set(x, y, z); document.querySelectorAll('.ov').forEach(e => e.style.display = 'none'); }, [x, y, z]);
    if (process.env.SHOT_PRE) await p.evaluate(process.env.SHOT_PRE);
    await p.waitForTimeout(500);
    // 19.0: SHOT_AB=1 → zelfde standpunt met de realistische laag uit (voor/) en aan (na/)
    if (process.env.SHOT_AB) {
      for (const [dir, on] of [['voor', false], ['na', true]]) {
        await p.evaluate((on) => { const g = window.blokGame(); g.settings.realism = on; g.mega?.setRealism?.(on); g.setRealism(on); }, on);
        await p.waitForTimeout(3000);
        await p.waitForFunction(() => window.blokGame().queue.length < 40, null, { timeout: 120000, polling: 2000 }).catch(() => console.log(name, dir, 'herladen niet volledig'));
        await p.evaluate(() => document.querySelectorAll('.ov').forEach(e => e.style.display = 'none'));
        await p.waitForTimeout(500);
        fs.mkdirSync(path.join(out, dir), { recursive: true });
        await p.screenshot({ path: path.join(out, dir, name + '.png'), timeout: 180000 });
      }
    } else await p.screenshot({ path: path.join(out, name + '.png'), timeout: 180000 });
    await p.evaluate(() => document.querySelectorAll('.ov').forEach(e => e.style.display = ''));
    // 18.2: tekenopdrachten, driehoeken, geometrieën en JS-geheugen op dit standpunt (SwiftShader: geen echte FPS)
    const info = await p.evaluate(async () => { const g = window.blokGame(), r = g.renderer.info; let n = 0; const t0 = performance.now(); await new Promise(res => { const f = () => { n++; if (performance.now() - t0 < 3000) requestAnimationFrame(f); else res(); }; requestAnimationFrame(f); });
      return { tekenopdrachten: r.render.calls, driehoeken: r.render.triangles, geometrieen: r.memory.geometries, heapMB: performance.memory ? Math.round(performance.memory.usedJSHeapSize / 1e6) : null, wachtrij: g.queue.length, fpsSwiftShader: +(n / ((performance.now() - t0) / 1000)).toFixed(1) }; });
    console.log(name, 'ok', JSON.stringify(info));
    if (process.env.SHOT_EVAL) console.log(name, 'eval', JSON.stringify(await p.evaluate(process.env.SHOT_EVAL)));
  }
  console.log('fouten:', errs.length ? errs.join(' | ') : 'geen');
  await b.close();
})();
