// TERRANOVA 19.0 — carrière: bouwopdracht 'ronde uitkijktoren' (js/career.js checkTask) met echte geplaatste blokken
// (nagebootste wereld, de ronde muur van js/worldtools.js). Een rechthoekige toren telt niet; zonder ladder of deur ook
// niet. De beloning is ViridCoin (spelgeld, js/economy.js TASK_PAY), geen echte betaling.
globalThis.document = { getElementById: () => null };
globalThis.localStorage = { getItem: () => null, setItem() {}, removeItem() {} };
const { Career, checkTask, TASKS } = await import('../js/career.js');
const { TASK_PAY } = await import('../js/economy.js');
const WT = await import('../js/worldtools.js');
const { B } = await import('../js/blocks.js');
const fails = [], ok = (c, m) => { if (!c) fails.push(m); }, R = {};
function world() {
  const V = new Map(), k = (x, y, z) => x + ',' + y + ',' + z;
  return { V, get: (x, y, z) => V.get(k(x, y, z)) || (y <= 0 ? B.STONE : 0), solidAt(x, y, z) { const v = this.get(x, y, z); return !!v && v !== B.DOOR && v !== B.LADDER; }, set: (x, y, z, v) => V.set(k(x, y, z), v) };
}
function tower(round, door = true, ladder = true, h = 9) {
  const w = world(), g = { world: w, toast() {}, player: { pos: { x: 7, y: 1, z: 7 } }, settings: {} }, C = new Career(g);
  const put = (x, y, z, b) => { w.set(x, y, z, b); C.placed.add(x + ',' + y + ',' + z); };
  const cells = round ? [...WT.roundWallCells([0, 1, 0], [14, h, 14])] : (function* () { for (let y = 1; y <= h; y++) for (let z = 0; z <= 14; z++) for (let x = 0; x <= 14; x++) if (x === 0 || z === 0 || x === 14 || z === 14) yield [x, y, z]; })();
  for (const [x, y, z] of cells) put(x, y, z, B.BRICK);
  if (door) { put(7, 1, 0, B.DOOR); put(7, 2, 0, B.DOOR); }
  if (ladder) for (let y = 1; y <= h; y++) put(7, y, 13, B.LADDER);
  return checkTask(C, 'toren');
}
R.taak = TASKS.find((t) => t.id === 'toren'); R.beloning_vc = TASK_PAY.toren;
const goed = tower(true); R.rond = { ok: goed.ok, waarom: goed.waarom, toren: goed.toren };
ok(goed.ok, 'ronde toren niet goedgekeurd: ' + goed.waarom.join('; '));
const vierkant = tower(false); R.vierkant = { ok: vierkant.ok, waarom: vierkant.waarom };
ok(!vierkant.ok && vierkant.waarom.some((w) => /niet rond/.test(w)), 'rechthoekige toren toch goedgekeurd');
ok(!tower(true, false).ok, 'toren zonder deur goedgekeurd');
ok(!tower(true, true, false).ok, 'toren zonder ladder goedgekeurd');
ok(!tower(true, true, true, 5).ok, 'te lage toren goedgekeurd');
ok(R.taak && TASK_PAY.toren > 0, 'opdracht of beloning ontbreekt');
console.log(JSON.stringify(R));
if (fails.length) { console.log('FOUT:\n- ' + fails.join('\n- ')); process.exit(1); }
console.log('OK carrière 19.0 (ronde uitkijktoren)');
