// TERRANOVA 19.0 — diagnose: waarom staan bussen 'niet vrij' op de weg (zelfde regels als tools/check-green.mjs)?
// Telt per soort probleem en per blok, met het hoogteverschil tussen bus en wegdek.
import * as A from '../js/greenisland.js';
import { B } from '../js/blocks.js';
const { LINES } = A;
const nm = (v) => Object.keys(B).find((k) => B[k] === v) || v;
const cache = new Map(), col = (x, z) => A._columnAt(Math.floor(x), Math.floor(z), cache);
const ROADBED = new Set([B.ASPHALT, B.LINE_WHITE, B.BUS_LANE, B.METAL, B.CONCRETE, B.COBBLE, B.SIDEWALK, B.BIKE_PATH, B.GRASS, B.LINE_YELLOW]);
const why = {}, per = {}, ex = []; let n = 0, bad = 0;
for (const L of A.BUS_LINES) for (let s = 10; s < L.len - 10; s += 40) for (const side of [1, -1]) {
  const p = L.at(s), off = L.trackAt(s) * side, x = p.x - p.tz * off, z = p.z + p.tx * off, { col: c, top } = col(x, z), by = Math.round(p.y);
  if (LINES.some((L2) => !L2.metro && L2.near(x, z, 8))) continue;
  n++;
  const sy = [by, by - 1, by + 1].find((y) => ROADBED.has(c[y]) && !c[y + 1]);
  let k = '';
  if (sy === undefined) { let t = top; k = `wegdek ${t - by > 0 ? '+' : ''}${t - by} (${nm(c[t])})`; }
  else for (let y = sy + 1; y <= sy + 4 && !k; y++) if (c[y] && c[y] !== B.LAMP) k = `boven: ${nm(c[y])} op +${y - sy}`;
  if (k) { bad++; const g = k.replace(/[+-]?\d+/, (m) => (Math.abs(+m) > 3 ? (+m > 0 ? '>+3' : '<-3') : m)); why[g] = (why[g] || 0) + 1; per[L.id] = (per[L.id] || 0) + 1; if (ex.length < 12) ex.push(`${L.id} s=${Math.round(s)} (${Math.round(x)},${Math.round(z)}) ${k}`); }
}
console.log({ punten: n, fout: bad });
console.log(Object.entries(why).sort((a, b) => b[1] - a[1]).slice(0, 15));
console.log(Object.entries(per).sort((a, b) => b[1] - a[1]).slice(0, 15));
console.log(ex.join('\n'));
