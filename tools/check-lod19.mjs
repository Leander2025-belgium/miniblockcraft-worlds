// TERRANOVA 19.0 — LOD voor bewoners/reizigers en voertuigen (zonder browser).
// Reizigers (js/travelers.js draw): tot 70 m volledig (romp, benen, hoofd, accessoire, kinderen), van 70 tot 220 m
// één silhouet per persoon, verder niets. Telt instanties met en zonder LOD voor dezelfde menigte.
// Voertuigen (js/traffic.js): de bestaande LOD-drempels (zonder interieur vanaf ±72 m, één vorm vanaf ±230 m) staan er nog.
import * as THREE from 'three';
import fs from 'node:fs';
const { Travelers } = await import('../js/travelers.js');
const fails = [], ok = (c, m) => { if (!c) fails.push(m); };
const scene = new THREE.Scene(), world = { solidAt: () => false, get: () => 0 };
const T = new Travelers(scene, world, {});
let id = 0; const mk = (d, group = 1) => ({ id: 't' + (++id), x: d, y: 120, z: 0, yaw: 0, state: 'lopen', group, prof: { shirt: 0x3366aa, acc: 'tas' }, shirt: 0x3366aa });
// menigte: 20 dichtbij (5 gezinnen van 3), 60 op 70–220 m (20 gezinnen), 10 heel ver
for (let i = 0; i < 20; i++) T.list.push(mk(5 + i * 3, i % 4 === 0 ? 3 : 1));
for (let i = 0; i < 60; i++) T.list.push(mk(75 + i * 2.4, i % 3 === 0 ? 3 : 1));
for (let i = 0; i < 10; i++) T.list.push(mk(300 + i));
T.draw({ x: 0, z: 0 });
const near = T.body.count, far = T.far.count, acc = T.acc.count;
const withLod = near * 3 + acc + far;
// zonder LOD: elk zichtbaar persoon (en kind) 3 blokken + accessoire
let ppl = 0, accs = 0; for (const t of T.list) { if (Math.hypot(t.x, t.z) > 220) continue; ppl += t.group || 1; accs++; }
const noLod = ppl * 3 + accs;
const R = { dichtbij_figuren: near, ver_silhouetten: far, accessoires: acc, instanties_met_lod: withLod, instanties_zonder_lod: noLod, lod: T.stats.lod };
ok(T.stats.lod.dichtbij === 20, 'dichtbij moeten 20 reizigers volledig getekend worden: ' + T.stats.lod.dichtbij);
ok(T.stats.lod.ver === 60, 'op 70–220 m moeten 60 silhouetten staan: ' + T.stats.lod.ver);
ok(far === 60 && withLod < noLod * 0.6, 'LOD bespaart te weinig: ' + withLod + ' tegen ' + noLod);
const src = fs.readFileSync(new URL('../js/traffic.js', import.meta.url), 'utf8');
ok(/a\.lodFar = .*d > 72/.test(src) && /a\.lodBox = .*d > 230/.test(src), 'voertuig-LOD-drempels ontbreken in traffic.js');
console.log(JSON.stringify(R));
if (fails.length) { console.log('FOUT:\n- ' + fails.join('\n- ')); process.exit(1); }
console.log('OK LOD 19.0 (reizigers en voertuigen)');
