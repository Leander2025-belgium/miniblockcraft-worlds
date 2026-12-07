// TERRANOVA 18.2: hoeveel van Munkbay is bebouwd, en waarom staat er op een plek geen gebouw?
// Steekproef om de 6 m in vierkanten rond het centrum en de benchmarkpositie (x 132100, z 26907, kijkrichting west).
import * as W from '../js/greenisland.js';
const AREAS = [['centrum (r 1,3 km)', 130500, 27500, 1300], ['benchmarkzicht (2 km west van x 132100)', 131100, 26907, 1000], ['Munkbay 4 km', 130500, 27500, 4000]];
const out = {};
for (const [name, cx, cz, r] of AREAS) {
  const c = {}, why = {}, fam = new Map(); let n = 0;
  const step = r > 2000 ? 24 : 6;
  for (let z = cz - r; z <= cz + r; z += step) for (let x = cx - r; x <= cx + r; x += step) {
    const i = W._lotInfo(x, z); c[i.k] = (c[i.k] || 0) + 1; n++;
    if (i.why) why[i.why] = (why[i.why] || 0) + 1;
    if (i.k === 'gebouw') fam.set(i.fam, (fam.get(i.fam) || 0) + 1);
  }
  const land = n - (c.water || 0) - (c.buiten || 0), pct = (k) => +(100 * (c[k] || 0) / land).toFixed(1);
  out[name] = { gebouw: pct('gebouw'), erf: pct('erf'), straat: pct('straat'), park: pct('park'), tuin: pct('tuin'), 'geen-gebouw': pct('geen-gebouw'), landmark: pct('landmark'), redenen: why, families: fam.size };
}
console.log(JSON.stringify(out, null, 1));
export default out;
