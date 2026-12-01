// TERRANOVA 17.0 — zelfgebouwde wegen in het verkeer, in de lege bouwwereld, zoals een speler het doet: met de
// wereldbouwer (gereedschap 'weg') twee wegen die elkaar kruisen, en met losse blokken een middenstreep op het gras.
// Daarna: de wegen worden herkend (rijstroken in het verkeersnet), er rijden auto's over de zelfgebouwde weg, de foute
// streep geeft een melding, en na bewaren en herladen zijn de wegen er nog en wordt er weer verkeer op gezet.
const { chromium } = require('playwright');
const fs = require('fs'), path = require('path');
const THREE_PATH = process.env.THREE_PATH || path.join(__dirname, '../../node_modules/three/build/three.module.js');
const SHOTS = process.env.SHOTS;
(async () => {
  const b = await chromium.launch({ args: ['--use-gl=angle', '--use-angle=swiftshader', '--enable-unsafe-swiftshader'] });
  const p = await b.newPage({ viewport: { width: 960, height: 600 } });
  const errs = []; p.on('pageerror', e => errs.push(e.message));
  await p.route('**/three.module.js', r => r.fulfill({ body: fs.readFileSync(THREE_PATH), contentType: 'application/javascript' }));
  await p.goto('http://localhost:8765/#debug');
  await p.evaluate(() => { for (const k of Object.keys(localStorage)) if (/bouwwereld/.test(k)) localStorage.removeItem(k); localStorage.setItem('blokstad-settings', JSON.stringify({ weather: 'clear', weatherSet: true, hour: 12, cycle: false, quality: 'fast', auto: false, view: 96 })); });
  try { await p.evaluate(() => new Promise((res) => { const r = indexedDB.deleteDatabase('blokstad'); r.onsuccess = r.onerror = r.onblocked = () => res(); })); } catch { /* geen database */ }
  await p.reload();
  const open = async () => { await p.evaluate(() => document.getElementById('btn-flat').click()); await p.waitForFunction(() => { const g = window.blokGame && window.blokGame(); return g && g.running && g.meta && g.meta.id === 'bouwwereld' && g.readyHere() && g.builtRoads; }, null, { timeout: 240000 }); };
  await open();
  const job = () => p.waitForFunction(() => !window.blokGame().builder.job, null, { timeout: 480000 }); // lang spoor: enkele minuten in SwiftShader
  const G = await p.evaluate(() => window.blokGame().meta.ground), X = 2000, Z = 2000;
  const tool = async (a, b2, k) => { await p.evaluate(([a, b2, k]) => { const g = window.blokGame(), Bd = g.builder; Bd.toggle(true); Bd.a = a; Bd.b = b2; Bd.world(k); }, [a, b2, k]); await job(); };
  await p.evaluate(([X, Z, G]) => { const g = window.blokGame(); g.player.fly = true; g.player.pos.set(X + 50, G + 30, Z + 70); }, [X, Z, G]);
  await tool([X, G, Z], [X + 100, G, Z], 'road');
  await tool([X + 50, G, Z - 50], [X + 50, G, Z + 50], 'road');
  // 17.0: twee sporen van 300 m (wereldbouwer) ten zuiden van de wegen, binnen het geladen gebied: treinen moeten erover rijden
  await tool([X - 100, G, Z + 80], [X + 200, G, Z + 80], 'rail');
  await tool([X - 100, G, Z + 110], [X + 200, G, Z + 110], 'rail'); // samen meer dan 500 m spoor: dan zet het verkeer treinen in
  // middenstreep op het gras (fout)
  await p.evaluate(async ([X, Z, G]) => { const g = window.blokGame(), BL = (await import('./js/blocks.js')).B; g.builder.begin(); for (let z = Z + 20; z < Z + 40; z++) g.builder.set(X + 90, G, z, BL.LINE_WHITE); g.builder.end?.(); }, [X, Z, G]);
  const toasts = [];
  await p.exposeFunction('__toast', (t) => toasts.push(t));
  await p.evaluate(() => { const g = window.blokGame(), old = g.toast.bind(g); g.toast = (t, ms) => { window.__toast(String(t)); return old(t, ms); }; });
  // wachten tot de wegen herkend zijn en er auto's op rijden
  const R = {};
  for (let i = 0; i < 120; i++) { await p.waitForTimeout(1000); R.wegen = await p.evaluate(() => { const g = window.blokGame(), tr = g.traffic, roads = tr.net ? [...tr.net.edges.values()].filter(e => e.net === 'road') : []; const cars = tr.agents.filter(a => !a.dead && a.kind === 'car'); return { ...g.builtRoads.stats, stroken: roads.filter(e => !e.conn).length, bochten: roads.filter(e => e.conn).length, autos: cars.length, opWeg: cars.filter(a => a.route && a.route[0] && a.route[0].e.net === 'road').length }; }); if (R.wegen.autos > 0 && R.wegen.stroken >= 8) break; }
  R.melding = toasts.find(t => /Weg niet in gebruik/.test(t)) || null;
  for (let i = 0; i < 90; i++) { R.spoor = await p.evaluate(() => { const g = window.blokGame(), tr = g.traffic; return { sporen: g.builtRoads.stats.sporen, spoorNet: Math.round(tr.net.len.rail), treinen: tr.agents.filter(a => !a.dead && a.kind === 'train').length }; }); if (R.spoor.treinen > 0) break; await p.waitForTimeout(1000); }
  // een auto rijdt echt: na een paar seconden een andere plek, nog op een zelfgebouwde strook
  R.rijdt = await p.evaluate(async () => { const tr = window.blokGame().traffic, a = tr.agents.find(q => !q.dead && q.kind === 'car'); if (!a) return null; const q0 = tr.behind(a, 0, {}); await new Promise(r => setTimeout(r, 4000)); const q1 = tr.behind(a, 0, {}); return { verplaatst: +Math.hypot(q1.x - q0.x, q1.z - q0.z).toFixed(1), dood: !!a.dead }; });
  // remlichten en richtingaanwijzers (17.0): auto's die naar het kruispunt rijden en afslaan, knipperen; wie vertraagt of stilstaat, remt
  await p.evaluate(([X, Z, G]) => { const g = window.blokGame(); g.player.pos.set(X + 50, G + 6, Z + 10); }, [X, Z, G]);
  R.lichten = await p.evaluate(async () => { const tr = window.blokGame().traffic, seen = { links: 0, rechts: 0, rem: 0, max: 0 }; for (let i = 0; i < 60; i++) { await new Promise(r => setTimeout(r, 500)); const c = tr.agents.filter(a => !a.dead && a.kind === 'car'); for (const a of c) { if (a.indicator) seen[a.indicator]++; if (a.brakeLight) seen.rem++; } seen.max = Math.max(seen.max, tr.carLights ? tr.carLights.count : 0); } return seen; });
  if (SHOTS) { fs.mkdirSync(SHOTS, { recursive: true }); await p.evaluate(([X, Z, G]) => { const g = window.blokGame(); g.builder.toggle(false); g.player.pos.set(X + 30, G + 14, Z + 25); g.player.yaw = -Math.PI * 0.8; g.player.pitch = -0.4; for (const el of document.querySelectorAll('.ov')) el.hidden = true; }, [X, Z, G]); await p.waitForTimeout(2500); await p.screenshot({ path: path.join(SHOTS, 'wegenverkeer17.png') }); }
  // bewaren en herladen
  await p.evaluate(() => document.getElementById('btn-save').click()); await p.waitForTimeout(2500);
  await p.reload(); await open();
  for (let i = 0; i < 120; i++) { await p.waitForTimeout(1000); R.naHerladen = await p.evaluate(() => { const g = window.blokGame(), tr = g.traffic; return { ...g.builtRoads.stats, autos: tr.agents.filter(a => !a.dead && a.kind === 'car').length }; }); if (R.naHerladen.rijstroken >= 8 && R.naHerladen.autos > 0) break; }
  console.log('wegenverkeer17:', JSON.stringify(R));
  console.log('fouten:', errs.length ? errs.join(' | ') : 'geen');
  const ok = R.wegen.stroken >= 8 && R.wegen.bochten >= 4 && R.wegen.autos > 0 && R.wegen.fouten >= 1 && R.melding && R.rijdt && R.rijdt.verplaatst > 2 && R.lichten.rem > 0 && (R.lichten.links + R.lichten.rechts) > 0 && R.lichten.max > 0 && R.spoor.sporen >= 1 && R.spoor.treinen > 0 && R.naHerladen.rijstroken >= 8 && R.naHerladen.autos > 0 && !errs.length;
  await b.close();
  console.log(ok ? 'wegenverkeer17 geslaagd' : 'WEGENVERKEER17 MISLUKT'); if (!ok) process.exit(1);
})();
