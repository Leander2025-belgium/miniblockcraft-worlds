// TERRANOVA 17.0 — nieuwe carrières zonder browser (js/career.js met een nagebootste spelwereld): piloot (opstijgen,
// 3 km op kruishoogte, landen; een harde landing kost punten), vrachtwagenchauffeur (ophalen en leveren op echte wegen
// van het verkeersnet), scheepskapitein (aanleggen verderop op het water). Elke dienst moet als 'klaar' in de
// geschiedenis komen, met XP; zonder rijbewijs geen loon (examen), met rijbewijs wel; dagelijkse uitdagingen tellen
// alleen de juiste soort dienst. De sandbox blijft: zonder dienst verandert er niets.
globalThis.document = { getElementById: () => null }; // geen DOM nodig
const { Career } = await import('../js/career.js');
const { LICENSES } = await import('../js/economy.js');
const fails = [], ok = (c, m) => { if (!c) fails.push(m); }, R = {};
const road = (x0, z0, x1, z1) => { const pts = []; for (let i = 0; i <= 20; i++) pts.push(x0 + (x1 - x0) * i / 20, 0, z0 + (z1 - z0) * i / 20); return pts; };
const edges = new Map([[1, { net: 'road', pts: road(0, 0, 3000, 0) }], [2, { net: 'road', pts: road(0, 600, 3000, 600) }], [3, { net: 'water', pts: road(0, 2000, 4000, 2000) }]]);
const toasts = [];
const g = { toast: (t) => toasts.push(t), player: { pos: { x: 0, y: 0, z: 0 } }, traffic: { net: { edges } }, settings: {} };
const C = new Career(g);
const drive = (d, steps) => { for (let i = 0; i < steps.length; i++) { steps[i](); C.update(0.5); if (!C.shift) return; } };
// ---- piloot ----
{
  const pl = { T: { name: 'Testtoestel' }, pos: { x: 0, y: 100, z: 0 }, speed: 0 }; g.drive = { pl, throttle: 0 };
  ok(C.available()?.kind === 'piloot', 'piloot: geen dienst aangeboden in de cockpit');
  C.startShift(); const st = [];
  for (let i = 0; i < 20; i++) st.push(() => { pl.speed = Math.min(70, pl.speed + 4); pl.pos.x += pl.speed * 0.5; });
  for (let i = 0; i < 20; i++) st.push(() => { pl.pos.y = Math.min(260, pl.pos.y + 10); pl.pos.x += pl.speed * 0.5; });
  for (let i = 0; i < 90; i++) st.push(() => { pl.pos.x += 70 * 0.5; });
  for (let i = 0; i < 60; i++) st.push(() => { pl.pos.y = Math.max(100, pl.pos.y - 5); pl.pos.x += pl.speed * 0.5; if (pl.pos.y <= 100) pl.speed = Math.max(0, pl.speed - 6); });
  drive(g.drive, st);
  if (C.shift) console.log("piloot nog bezig:", JSON.stringify({ served: C.shift.served, dist: Math.round(C.shift.dist), maxAlt: C.shift.maxAlt, airborne: C.shift.airborne, left: C.shift.left }));
  const h = C.p.history[0]; R.piloot = { resultaat: h?.resultaat, score: h?.score, xp: h?.xp, stappen: h?.haltes?.map(x => x.halte), examen: h?.examen };
  ok(h && h.soort === 'piloot' && h.resultaat === 'klaar' && h.score >= 60 && h.bediend === 3, 'piloot: vlucht niet goed afgerond ' + JSON.stringify(R.piloot));
}
// ---- vrachtwagenchauffeur ----
{
  const car = { secs: [{ m: 'van' }], speed: 0 }; g.drive = { mode: 'drive', car }; g.player.pos = { x: 0, y: 0, z: 0 };
  ok(C.available()?.kind === 'vracht', 'vracht: geen dienst aangeboden in een bestelwagen');
  const S = C.startShift(); const goTo = (q) => { const st = []; for (let i = 0; i < 400; i++) st.push(() => { const p = g.player.pos, dx = q.x - p.x, dz = q.z - p.z, d = Math.hypot(dx, dz); const v = d > 12 ? 12 : 0; car.speed = v; if (d > 0.1) { const k = Math.min(1, (v * 0.5) / d); p.x += dx * k; p.z += dz * k; } }); return st; };
  const pick = S.pickup, drop = S.drop; drive(g.drive, goTo(pick)); const mid = C.shift && C.shift.stage; drive(g.drive, goTo(drop));
  const h = C.p.history[0]; R.vracht = { resultaat: h?.resultaat, score: h?.score, stappen: h?.haltes?.map(x => x.halte), naOphalen: mid };
  ok(h && h.soort === 'vracht' && h.resultaat === 'klaar' && mid === 1 && h.haltes.map(x => x.halte).join() === 'lading opgehaald,afgeleverd', 'vracht: niet opgehaald en geleverd ' + JSON.stringify(R.vracht));
}
// ---- scheepskapitein ----
{
  const a = { kind: 'ship', v: 0 }; g.drive = { mode: 'drive', a }; g.player.pos = { x: 0, y: 0, z: 2000 };
  ok(C.available()?.kind === 'schip', 'schip: geen dienst aangeboden aan het roer');
  const S = C.startShift(), q = S.dest, st = [];
  for (let i = 0; i < 1200; i++) st.push(() => { const p = g.player.pos, dx = q.x - p.x, dz = q.z - p.z, d = Math.hypot(dx, dz); a.v = d > 40 ? Math.min(10, (a.v || 0) + 0.3) : 0; if (d > 0.1) { const k = Math.min(1, (a.v * 0.5) / d); p.x += dx * k; p.z += dz * k; } });
  drive(g.drive, st);
  const h = C.p.history[0]; R.schip = { resultaat: h?.resultaat, score: h?.score };
  ok(h && h.soort === 'schip' && h.resultaat === 'klaar', 'schip: niet aangelegd ' + JSON.stringify(R.schip));
}
// ---- rijbewijzen, loon, uitdagingen, sandbox ----
R.rijbewijzen = Object.keys(C.p.licenses || {});
ok(['vracht', 'piloot', 'schip'].every(k => LICENSES[k]), 'rijbewijs ontbreekt voor een nieuwe soort');
ok(R.rijbewijzen.includes('piloot') && R.rijbewijzen.includes('vracht'), 'examen niet gehaald na een goede dienst: ' + R.rijbewijzen);
const ev = C.eco.event.bind(C.eco); C.p.daily = { date: new Date().toISOString().slice(0, 10), items: [{ id: 'dienst-rail', prog: 0, done: false }, { id: 'vlucht', prog: 0, done: false }] };
ev('shift', 1, { kind: 'piloot', score: 80 }); R.uitdagingen = C.p.daily.items.map(i => i.id + ':' + i.done);
ok(!C.p.daily.items[0].done && C.p.daily.items[1].done, 'uitdaging telt de verkeerde soort dienst: ' + R.uitdagingen);
g.drive = null; ok(C.available() === null && !C.shift, 'zonder voertuig toch een dienst (sandbox)');
console.log(JSON.stringify(R, null, 1));
if (fails.length) { console.log('FOUT:\n' + fails.join('\n')); process.exit(1); }
console.log('alles goed');
