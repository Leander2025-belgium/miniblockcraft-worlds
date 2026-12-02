// TERRANOVA 17.0 — straatmeubilair in echte steden (js/osm.js), zonder browser, op een nagebootste kaart:
// een park met een voetpad, een voetgangersstraat en een gewone weg op een licht hellend terrein.
// - langs de voetpaden staan banken, vuilnisbakken en lantaarns (ongeveer om de 30 m),
// - niets staat op de weg, in het water of zweeft (er is altijd vaste grond onder),
// - heeft de kaart zelf banken, dan worden er geen bijgezet.
import { parseOSM, rasterize } from '../js/osm.js';
import { CITY } from '../js/frankfurt.js';
import { mapMX, tileCenter } from '../js/bigmap.js';
import { B } from '../js/blocks.js';
const map = { ...CITY }, T = map.tile, c = tileCenter(map, 10, 10), mx = mapMX(map);
const fails = [], ok = (v, m) => { if (!v) fails.push(m); }, R = {};
const ll = (x, z) => [c.lat - z / 110574, c.lon + x / mx]; // meter t.o.v. het midden van de tegel
function build(withBench) {
  const el = []; let id = 1; const node = (x, z, tags) => { const [lat, lon] = ll(x, z); el.push({ type: 'node', id, lat, lon, ...(tags ? { tags } : {}) }); return id++; };
  const way = (pts, tags) => { const nodes = pts.map(([x, z]) => node(x, z)); el.push({ type: 'way', id: id++, nodes, tags }); };
  way([[-60, -60], [60, -60], [60, 10], [-60, 10], [-60, -60]], { leisure: 'park' });
  way([[-55, -25], [55, -25]], { highway: 'footway' });                 // pad door het park
  way([[-55, 40], [55, 40]], { highway: 'pedestrian' });               // voetgangersstraat
  way([[-60, 25], [60, 25]], { highway: 'residential' });              // gewone weg
  if (withBench) node(0, -22, { amenity: 'bench' });
  return parseOSM(JSON.stringify({ elements: el }));
}
const count = (r) => {
  const H = r.H, out = { banken: 0, bakken: 0, lantaarns: 0, opWeg: 0, zwevend: 0 };
  for (let z = 0; z < T; z++) for (let x = 0; x < T; x++) {
    const base = (z * T + x) * H; let top = 0; for (let y = H - 1; y > 0; y--) if (r.vox[base + y]) { top = y; break; }
    const b = r.vox[base + top], below = r.vox[base + top - 1];
    if (b === B.PLANKS || b === B.PAINT_GREEN || b === B.LAMP) {
      let y = top - 1; while (y > 0 && r.vox[base + y] === B.POST) y--;
      const g = r.vox[base + y];
      if (!g || g === B.WATER) out.zwevend++;
      if (g === B.ASPHALT || g === B.LINE_WHITE) out.opWeg++;
      if (b === B.PLANKS && below !== B.PLANKS) out.banken++; else if (b === B.PAINT_GREEN) out.bakken++; else if (b === B.LAMP) out.lantaarns++;
    }
  }
  return out;
};
const elev = (la, lo) => 30 + (lo - c.lon) * mx * 0.03;
R.zonder = count(rasterize(build(false), c.lat, c.lon, T, null, 1, { mx, ox: 10 * T, oz: 10 * T, elev }));
R.metBankOpKaart = count(rasterize(build(true), c.lat, c.lon, T, null, 1, { mx, ox: 10 * T, oz: 10 * T, elev }));
ok(R.zonder.banken >= 4 && R.zonder.bakken >= 2, 'te weinig straatmeubilair langs de voetpaden ' + JSON.stringify(R.zonder));
ok(R.zonder.opWeg === 0 && R.zonder.zwevend === 0, 'meubilair op de weg of zwevend ' + JSON.stringify(R.zonder));
ok(R.metBankOpKaart.banken <= 2, 'banken bijgezet terwijl de kaart er zelf heeft ' + JSON.stringify(R.metBankOpKaart));
console.log(JSON.stringify(R));
if (fails.length) { console.log('FOUT:\n' + fails.join('\n')); process.exit(1); }
console.log('alles goed');
