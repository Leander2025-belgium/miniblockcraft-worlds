// TERRANOVA 18.1 fase 2b: plattegrond van het straatniveau (GL+1) en de metrohal (METRO.y) van Grand Central als PNG
globalThis.localStorage = { getItem: () => null, setItem() {} };
import fs from 'fs'; import zlib from 'zlib';
const GC = await import('../js/greenisland-gc.js'), A = await import('../js/greenisland.js'), { B } = await import('../js/blocks.js');
const mode = process.argv[2] || 'hal', out = process.argv[3] || 'gc-' + mode + '.png';
const x0 = GC.SB.x0 - 4, x1 = GC.SB.x1 + 4, z0 = GC.CZ + GC.SB.o0 - 4, z1 = GC.CZ + GC.SB.o1 + 4, W = x1 - x0, H = z1 - z0, cache = new Map();
const pal = { [B.ASPHALT]: [60, 60, 66], [B.LINE_WHITE]: [240, 240, 240], [B.LINE_YELLOW]: [240, 200, 40], [B.TILE]: [200, 200, 190], [B.COBBLE]: [120, 110, 100], [B.METAL]: [150, 160, 170], [B.GLASS]: [140, 200, 230], [B.DEPARTURE_BOARD]: [20, 20, 120], [B.BENCH]: [140, 90, 40], [B.PANEL_WHITE]: [250, 250, 250], [B.PLANKS]: [190, 150, 90], [B.ESCALATOR]: [90, 90, 90], [B.BALLAST]: [110, 100, 90], [B.CONCRETE]: [170, 170, 170], [B.ELEVATOR]: [200, 60, 200], [B.PAINT_RED]: [220, 30, 30] };
const img = Buffer.alloc(W * H * 3);
for (let z = 0; z < H; z++) for (let x = 0; x < W; x++) {
  const { col } = A._columnAt(x0 + x, z0 + z, cache); const ys = mode === 'metro' ? [GC.METRO.y + 1, GC.METRO.y, GC.METRO.y - 1] : [GC.GL + 2, GC.GL + 1, GC.GL];
  let c = [0, 0, 0]; for (const y of ys) if (col[y]) { c = pal[col[y]] || [100, 140, 100]; break; }
  img.set(c, (z * W + x) * 3);
}
const raw = Buffer.alloc((W * 3 + 1) * H); for (let z = 0; z < H; z++) { raw[z * (W * 3 + 1)] = 0; img.copy(raw, z * (W * 3 + 1) + 1, z * W * 3, (z + 1) * W * 3); }
const crc = (b) => { let c = ~0; for (const x of b) { c ^= x; for (let k = 0; k < 8; k++) c = c & 1 ? (c >>> 1) ^ 0xedb88320 : c >>> 1; } return ~c >>> 0; };
const chunk = (t, d) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(t), d]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([l, td, c]); };
const ih = Buffer.alloc(13); ih.writeUInt32BE(W, 0); ih.writeUInt32BE(H, 4); ih[8] = 8; ih[9] = 2;
fs.writeFileSync(out, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ih), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
console.log('geschreven', out, W + '×' + H);
