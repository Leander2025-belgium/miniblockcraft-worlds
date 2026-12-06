// 18.1: bovenaanzicht en dwarsdoorsnede van Munkbay Grand Central (PNG): node tools/render-gc.mjs <map> [plat|dek|hal]
// plat = bovenste blok; dek = laag Y+1..Y+4 (perrons); hal = laag GL+1..GL+3 (reizigersvloer)
import { generateTile } from '../js/greenisland.js';
import * as GC from '../js/greenisland-gc.js';
import { BLOCKS } from '../js/blocks.js';
import { PNG } from 'pngjs';
import fs from 'fs';
const out = process.argv[2] || '.', mode = process.argv[3] || 'plat', T = 128;
const X0 = GC.REGION.x0 - 40, X1 = GC.REGION.x1 + 40, Z0 = GC.REGION.z0 - 40, Z1 = GC.REGION.z1 + 40, S = mode === 'plat' ? 1 : 2;
const W = X1 - X0, H = Z1 - Z0, png = new PNG({ width: W * S, height: H * S });
const tiles = new Map();
const tile = (tx, tz) => { const k = tx + ',' + tz; if (!tiles.has(k)) tiles.set(k, generateTile(tx, tz)); return tiles.get(k); };
for (let z = Z0; z < Z1; z++) for (let x = X0; x < X1; x++) {
  const t = tile(Math.floor(x / T), Math.floor(z / T)), lx = x - Math.floor(x / T) * T, lz = z - Math.floor(z / T) * T, i = (lz * T + lx) * t.H;
  let c = [10, 10, 14], ylo = 0, yhi = t.H - 1;
  if (mode === 'dek') { ylo = GC.Y + 1 - t.y0; yhi = GC.Y + 4 - t.y0; }
  if (mode === 'hal') { ylo = GC.GL - t.y0; yhi = GC.GL + 3 - t.y0; }
  for (let y = yhi; y >= Math.max(0, ylo); y--) { const b = t.vox[i + y]; if (b) { const sh = mode === 'plat' ? Math.min(1.2, 0.55 + (y + t.y0) / 140) : 1 - (yhi - y) * 0.15; c = BLOCKS[b].color.map(v => Math.min(255, v * sh)); break; } }
  for (let a = 0; a < S; a++) for (let b2 = 0; b2 < S; b2++) { const p = (((z - Z0) * S + a) * W * S + (x - X0) * S + b2) * 4; png.data[p] = c[0]; png.data[p + 1] = c[1]; png.data[p + 2] = c[2]; png.data[p + 3] = 255; }
}
fs.writeFileSync(`${out}/gc-${mode}.png`, PNG.sync.write(png));
console.log(`${out}/gc-${mode}.png`, W * S, H * S);
