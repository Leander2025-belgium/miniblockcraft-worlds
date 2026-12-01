// TERRANOVA 17.0 — wereldkiezer in het hoofdmenu: alle kaarten zichtbaar (computer en telefoon rechtop), niets
// steekt buiten het scherm behalve de horizontaal scrollbare kaartenrij, en een klik op een kaart start echt die wereld
// (Megatower City en de bouwwereld). Daarna is 'Verder spelen' de eerste kaart. Schermafdrukken met SHOTS=map.
const { chromium, devices } = require('playwright');
const fs = require('fs'), path = require('path');
const THREE_PATH = process.env.THREE_PATH || path.join(__dirname, '../../node_modules/three/build/three.module.js');
const SHOTS = process.env.SHOTS;
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const R = {}, errs = [];
  for (const [naam, opts] of [['computer', { viewport: { width: 1280, height: 760 } }], ['telefoon', { ...devices['Pixel 7'] }]]) {
    const ctx = await b.newContext(opts), p = await ctx.newPage(); p.on('pageerror', e => errs.push(naam + ': ' + e.message));
    await p.route('**/three.module.js', r => r.fulfill({ body: fs.readFileSync(THREE_PATH), contentType: 'application/javascript' }));
    await p.route(/tile\.openstreetmap|nominatim|overpass|elevation/, r => r.abort());
    await p.goto('http://localhost:8765/#debug');
    await p.evaluate(() => localStorage.setItem('blokstad-settings', JSON.stringify({ quality: 'fast', view: 64, auto: false, cycle: false, hour: 12, weather: 'clear', weatherSet: true })));
    await p.reload();
    await p.waitForSelector('.tn-world[data-world]');
    R[naam] = await p.evaluate(() => { const cards = [...document.querySelectorAll('.tn-world[data-world]')]; const vw = document.documentElement.clientWidth;
      return { kaarten: cards.length, knoppenBestaan: cards.every(c => document.getElementById(c.dataset.world)), bodyBreedte: document.body.scrollWidth <= vw + 1, rijScrollt: getComputedStyle(document.getElementById('tn-worlds')).overflowX }; });
    if (SHOTS) { fs.mkdirSync(SHOTS, { recursive: true }); await p.screenshot({ path: path.join(SHOTS, `interface17-menu-${naam}.png`) }); }
    if (naam === 'computer') {
      await p.click('.tn-world[data-world="btn-mega"]');
      R.megaStart = await p.waitForFunction(() => { const g = window.blokGame && window.blokGame(); return g && g.running && g.mega ? g.meta.id : false; }, null, { timeout: 300000 }).then(h => h.jsonValue()).catch(() => null);
      if (process.env.DBG) console.log('mega gestart', R.megaStart);
      await p.evaluate(() => { window.blokGame().setPaused?.(true); document.getElementById('btn-exit').click(); }); // terug naar het menu zoals een speler
      await p.waitForSelector('.tn-world[data-world]', { timeout: 60000 });
      R.verderSpelen = await p.evaluate(() => { const t = document.getElementById('tw-last'); return t && !t.hidden ? document.getElementById('tw-last-name').textContent : null; });
      await p.click('.tn-world[data-world="btn-flat"]');
      R.bouwStart = await p.waitForFunction(() => { const g = window.blokGame && window.blokGame(); return g && g.running && g.meta && g.meta.id === 'bouwwereld' ? g.meta.id : false; }, null, { timeout: 180000 }).then(h => h.jsonValue()).catch(() => null);
    }
    await ctx.close();
  }
  console.log('interface17:', JSON.stringify(R));
  console.log('fouten:', errs.length ? errs.join(' | ') : 'geen');
  const ok = ['computer', 'telefoon'].every(k => R[k].kaarten === 7 && R[k].knoppenBestaan && R[k].bodyBreedte && R[k].rijScrollt === 'auto') && R.megaStart === 'megatower' && R.verderSpelen && R.bouwStart === 'bouwwereld' && !errs.length;
  await b.close();
  console.log(ok ? 'interface17 geslaagd' : 'INTERFACE17 MISLUKT'); if (!ok) process.exit(1);
})();
