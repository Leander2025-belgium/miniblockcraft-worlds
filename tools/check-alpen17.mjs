// TERRANOVA 17.0 — Alpen: bergmeren, rotsblokken en puinhellingen (js/alpen.js), zonder browser.
// Per bergmeer: de tegels rond het meer opbouwen en controleren dat
// - er water is (een echt meer, minstens 2000 m² wateroppervlak),
// - het water nergens weglekt: geen waterblok met lucht naast zich op dezelfde hoogte,
// - de oever geen loodrechte muur heeft: tussen buurkolommen hoogstens 3 m verschil binnen de kom (rotsblokken buiten beschouwing),
// - er geen spoor, gebouw of kabelbaanstation in de kom ligt.
// Daarnaast: rotsblokken en puin komen voor (op een steekproef van tegels boven de boomgrens).
import { B } from '../js/blocks.js';
const A = await import('../js/alpen.js');
const T = A.T, fails = [], ok = (c, m) => { if (!c) fails.push(m); }, R = { meren: [] };
ok(A.TARNS.length >= 6, 'te weinig bergmeren: ' + A.TARNS.length);
const tiles = new Map(), tile = (tx, tz) => { const k = tx + ',' + tz; if (!tiles.has(k)) tiles.set(k, A.generateTile(tx, tz)); return tiles.get(k); };
const at = (x, y, z) => { const t = tile(Math.floor(x / T), Math.floor(z / T)), lx = x - Math.floor(x / T) * T, lz = z - Math.floor(z / T) * T, yy = y - t.y0; return yy < 0 ? B.STONE : yy >= t.H ? 0 : t.vox[(lz * T + lx) * t.H + yy]; };
const TREE = new Set(Object.entries(B).filter(([k]) => /LEAVES|LOG|WOOD|TRUNK|PINE|BIRCH|SPRUCE|FLOWERS|SNOW/.test(k)).map(([, v]) => v));
const topAt = (x, z) => { const t = tile(Math.floor(x / T), Math.floor(z / T)), lx = x - Math.floor(x / T) * T, lz = z - Math.floor(z / T) * T, i = (lz * T + lx) * t.H; for (let y = t.H - 1; y >= 0; y--) if (t.vox[i + y] && !TREE.has(t.vox[i + y])) return t.y0 + y; return t.y0; };
const BAD = new Set([B.RAIL, B.METAL, B.BALLAST, B.PLANKS, B.BRICK, B.GLASS].filter(Boolean));
for (const t of A.TARNS) {
  const r = Math.ceil(Math.max(t.rx, t.rz) * 1.9), x0 = Math.round(t.x - r), z0 = Math.round(t.z - r);
  let water = 0, leaks = 0, wall = 0, bad = 0, m0 = null;
  for (let z = z0; z <= z0 + 2 * r; z++) for (let x = x0; x <= x0 + 2 * r; x++) {
    if (at(x, t.level, z) === B.WATER) { water++; for (const [dx, dz] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) if (at(x + dx, t.level, z + dz) === 0) leaks++; }
    const c = Math.cos(t.rot), s = Math.sin(t.rot), u = ((x - t.x) * c + (z - t.z) * s) / t.rx, v = (-(x - t.x) * s + (z - t.z) * c) / t.rz, d = Math.hypot(u, v);
    if (d < 1.7) { const h0 = topAt(x, z), h1 = topAt(x + 1, z), h2 = topAt(x, z + 1); if (Math.abs(h0 - h1) > 3 || Math.abs(h0 - h2) > 3) wall++; if (BAD.has(at(x, h0, z))) { bad++; if (bad === 1) m0 = [x, h0, z, at(x, h0, z)]; } }
  }
  const m = { naam: t.name, peil: t.level, water, lekken: leaks, steil: wall, bebouwing: bad, eerste: m0 };
  R.meren.push(m);
  ok(water >= 2000, `${t.name}: te weinig water (${water} m²)`);
  ok(leaks === 0, `${t.name}: water lekt op ${leaks} plaatsen`);
  ok(wall <= water * 0.01, `${t.name}: ${wall} steile overgangen in de kom`);
  ok(bad === 0, `${t.name}: spoor of gebouw in de kom`);
  tiles.clear();
}
// rotsblokken en puin: steekproef van tegels rond de toppen buiten de oude berg
let boulders = 0, scree = 0, n = 0;
for (let tz = 20; tz < 380 && n < 40; tz += 37) for (let tx = 20; tx < 380 && n < 40; tx += 41) {
  if (tx >= A.TOFF && tz >= A.TOFF && tx < A.TOFF + 110 && tz < A.TOFF + 110) continue;
  const tl = A.generateTile(tx, tz); n++;
  for (let i = 0; i < T * T; i++) { let top = -1; for (let y = tl.H - 1; y >= 0; y--) if (tl.vox[i * tl.H + y]) { top = y; break; } if (top < 2) continue;
    const b = tl.vox[i * tl.H + top], gx = tx * T + (i % T), gz = tz * T + Math.floor(i / T);
    if ((b === B.STONE || b === B.GRANITE || b === B.ASHLAR || b === B.GRAVEL) && tl.y0 + top >= A.groundAt(gx, gz) + 1 && !A.TARNS.some(t => Math.hypot(gx - t.x, gz - t.z) < 400)) boulders++;
    if (b === B.COBBLE) scree++; }
}
R.steekproef = { tegels: n, rotsblokkolommen: boulders, puinkolommen: scree };
ok(boulders > 200 && boulders < T * T * n * 0.08 && scree > 200, 'te weinig rotsblokken of puin ' + JSON.stringify(R.steekproef));
console.log(JSON.stringify(R, null, 1));
if (fails.length) { console.log('FOUT:\n' + fails.join('\n')); process.exit(1); }
console.log('alles goed');
