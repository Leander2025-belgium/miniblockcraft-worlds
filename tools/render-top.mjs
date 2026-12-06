// TERRANOVA 18.1: bovenaanzicht (bovenste blok per kolom) van een stuk Greenisland als PNG — node tools/render-top.mjs x0 z0 x1 z1 stap uit.png
globalThis.localStorage = { getItem: () => null, setItem() {} };
import fs from 'fs'; import zlib from 'zlib';
const A = await import('../js/greenisland.js'), { B } = await import('../js/blocks.js');
const [x0, z0, x1, z1, st] = process.argv.slice(2, 7).map(Number), out = process.argv[7] || 'top.png';
const W = Math.floor((x1 - x0) / st), H = Math.floor((z1 - z0) / st), cache = new Map();
const pal = { [B.WATER]: [40, 90, 180], [B.GRASS]: [80, 150, 70], [B.TILE]: [215, 210, 195], [B.COBBLE]: [130, 120, 110], [B.LIMESTONE]: [230, 225, 200], [B.PLANKS]: [180, 140, 80], [B.PAINT_WHITE]: [250, 250, 250], [B.PAINT_BLUE]: [40, 60, 200], [B.ASPHALT]: [60, 60, 66], [B.SIDEWALK]: [170, 170, 170], [B.CONCRETE]: [160, 160, 160], [B.SAND]: [220, 200, 140], [B.LEAVES]: [30, 110, 40], [B.BIRCH_LOG]: [200, 190, 160], [B.LAMP]: [255, 230, 120], [B.POST]: [60, 60, 60], [B.GLASS]: [150, 210, 240], [B.GLASS_BLUE]: [70, 120, 220], [B.PANEL_WHITE]: [240, 240, 240], [B.MARBLE]: [235, 235, 235] };
const img = Buffer.alloc(W * H * 3);
for (let j = 0; j < H; j++) for (let i = 0; i < W; i++) { const { col } = A._columnAt(x0 + i * st, z0 + j * st, cache); let y = 300; while (y > 1 && !col[y]) y--; img.set(pal[col[y]] || [120, 110, 100], (j * W + i) * 3); }
const raw = Buffer.alloc((W * 3 + 1) * H); for (let z = 0; z < H; z++) img.copy(raw, z * (W * 3 + 1) + 1, z * W * 3, (z + 1) * W * 3);
const crc = (b) => { let c = ~0; for (const x of b) { c ^= x; for (let k = 0; k < 8; k++) c = c & 1 ? (c >>> 1) ^ 0xedb88320 : c >>> 1; } return ~c >>> 0; };
const chunk = (t, d) => { const l = Buffer.alloc(4); l.writeUInt32BE(d.length); const td = Buffer.concat([Buffer.from(t), d]); const c = Buffer.alloc(4); c.writeUInt32BE(crc(td)); return Buffer.concat([l, td, c]); };
const ih = Buffer.alloc(13); ih.writeUInt32BE(W, 0); ih.writeUInt32BE(H, 4); ih[8] = 8; ih[9] = 2;
fs.writeFileSync(out, Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ih), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]));
console.log('geschreven', out, W + '×' + H);
