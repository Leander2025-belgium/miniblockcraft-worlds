// TERRANOVA 17.0 — referentietreinmodel Terranova Express (js/train-tx17.js), zonder browser:
// - past binnen het profiel van het spoor (breedte 4,3 m, hoogte 6,3 m met de stroomafnemer, lengte = rijtuig)
// - alle buitenvlakken van bak en neus wijzen naar buiten (anders zijn ze onzichtbaar met enkelzijdige materialen)
// - drie detailniveaus met dalende kosten: volledig > midden > ver
// - de neus loopt naar voren dicht (punt smaller en lager dan de bak), deuren en draaistellen op de goede plek
import * as THREE from 'three';
import { mergeGeometries } from 'three/examples/jsm/utils/BufferGeometryUtils.js';
import { shellParts, CAR_BASE } from '../js/trainshell.js';
import { _test as TX } from '../js/train-tx17.js';
const fails = [], ok = (c, m) => { if (!c) fails.push(m); }, R = {};
const tris = (o) => Object.values(o || {}).reduce((n, g) => n + (g ? g.attributes.position.count / 3 : 0), 0);
const bbox = (o) => { const b = new THREE.Box3(); for (const g of Object.values(o)) if (g) { g.computeBoundingBox(); b.union(g.boundingBox); } return b; };
for (const type of ['txCab', 'txMid']) {
  const d = { type, L: 26, doors: type === 'txCab' ? [2, 17] : [2, 23] }, s = shellParts(d, [1, 2]);
  const b = bbox(s.body), r = { volledig: tris(s.body) + tris(s.bogie) * 2 + tris(s.panto), midden: tris(s.mid), ver: tris(s.lod), deuren: s.doorsZ.length, draaistellen: s.bogieZ };
  r.maat = [b.min.x, b.max.x, b.min.y, b.max.y, b.min.z, b.max.z].map(v => +v.toFixed(2));
  ok(b.max.x - b.min.x <= 4.3 && b.max.y <= 6.0 && b.min.y >= 0 && b.min.z >= -13.3 && b.max.z <= 13.3, `${type}: past niet in het profiel ${r.maat}`);
  ok(r.volledig > 3 * r.midden && r.midden > 2 * r.ver, `${type}: detailniveaus niet dalend ${JSON.stringify(r)}`);
  ok(CAR_BASE[type], `${type}: geen basistype voor het interieur`);
  // buitenvlakken van de bak (paint): normaal van elke driehoek tegenover het middelpunt van de doorsnede (0, 3.2)
  const z0 = -12.85, zN = type === 'txCab' ? 13 - TX.NOSE : 12.85;
  const parts = [TX.loft(TX.FINE, [TX.st(z0), TX.st(zN)]), TX.cap(TX.FINE, TX.st(z0), false)];
  if (type === 'txCab') parts.push(TX.loft(TX.FINE, TX.noseStations(zN, 14)), TX.cap(TX.FINE, TX.st(13, 1), true)); else parts.push(TX.cap(TX.FINE, TX.st(zN), true));
  const g = mergeGeometries(parts.map(q => q.toNonIndexed())), p = g.attributes.position; let out = 0, inn = 0;
  const a = new THREE.Vector3(), bb = new THREE.Vector3(), c = new THREE.Vector3(), n = new THREE.Vector3(), m = new THREE.Vector3();
  for (let i = 0; i < p.count; i += 3) {
    a.fromBufferAttribute(p, i); bb.fromBufferAttribute(p, i + 1); c.fromBufferAttribute(p, i + 2);
    n.subVectors(bb, a).cross(m.subVectors(c, a)); if (n.lengthSq() < 1e-10) continue;
    const mx = (a.x + bb.x + c.x) / 3, my = (a.y + bb.y + c.y) / 3, mz = (a.z + bb.z + c.z) / 3;
    const dir = new THREE.Vector3(mx, my - 3.2, mz > zN - 0.01 ? (mz - zN + 0.3) * 0.6 : mz < z0 + 0.01 ? -1 : 0);
    if (Math.abs(n.dot(dir)) < 1e-6) continue; if (n.dot(dir) > 0) out++; else inn++;
  }
  r.naarBuiten = +(out / (out + inn)).toFixed(3);
  ok(r.naarBuiten > 0.97, `${type}: ${r.naarBuiten} van de vlakken wijst naar buiten`);
  if (type === 'txCab') {
    // neus: de doorsnede vooraan is veel kleiner dan de bak
    const bp = s.body.paint.attributes.position, front = []; for (let i = 0; i < bp.count; i++) if (bp.getZ(i) > 12.9) front.push([bp.getX(i), bp.getY(i)]);
    const w = Math.max(...front.map(q => Math.abs(q[0]))), h = Math.max(...front.map(q => q[1]));
    r.punt = { halveBreedte: +w.toFixed(2), hoogte: +h.toFixed(2) };
    ok(w < 0.5 && h < 2.2, 'neus loopt niet dicht ' + JSON.stringify(r.punt));
    ok(s.panto && s.pantoAt && s.signAt && s.signAt[2] > 7 && s.signAt[2] < 13, 'stroomafnemer of bestemmingsbord ontbreekt of staat verkeerd');
    ok(tris({ l: s.body.light }) >= 20, 'te weinig lichten op de neus');
  }
  R[type] = r;
}
console.log(JSON.stringify(R, null, 1));
if (fails.length) { console.log('FOUT:\n' + fails.join('\n')); process.exit(1); }
console.log('alles goed');
