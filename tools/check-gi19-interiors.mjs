// TERRANOVA 19.0 — Greenisland interieurs in de echte tegels (generateTile):
// - Grand Mall: 6 lagen; gevarieerde winkels (supermarkt met koelwanden en groente, kleding met paspoppen,
//   elektronica met tv-wand, restaurants met keuken, bioscoopfoyer met kaartjesautomaten en snackbar, twee
//   bioscoopzalen); elke winkelunit heeft een kassa;
// - strandhotels: lobby (receptie, lounge) en drie kamertypes (standaard, twin, suite) met badkamer.
import * as W from '../js/greenisland.js';
import { B } from '../js/blocks.js';

let fail = 0; const bad = (m) => { fail++; console.log('FOUT:', m); };
const T = 128, tiles = new Map(), tile = (tx, tz) => { const k = tx + ',' + tz; if (!tiles.has(k)) tiles.set(k, W.generateTile(tx, tz)); return tiles.get(k); };
const tally = (b0) => { const c = {}; for (let tz = Math.floor(b0.z0 / T); tz <= Math.floor(b0.z1 / T); tz++) for (let tx = Math.floor(b0.x0 / T); tx <= Math.floor(b0.x1 / T); tx++) { const t = tile(tx, tz);
  for (let z = Math.max(b0.z0, tz * T); z <= Math.min(b0.z1, tz * T + T - 1); z++) for (let x = Math.max(b0.x0, tx * T); x <= Math.min(b0.x1, tx * T + T - 1); x++) { const b = ((z - tz * T) * T + (x - tx * T)) * t.H; for (let y = 0; y < t.H; y++) { const v = t.vox[b + y]; if (v) c[v] = (c[v] || 0) + 1; } } } return c; };
const name = (id) => Object.keys(B).find((k) => B[k] === +id);
const out = {};

const mall = W.BLD.find((b) => b.name === 'Munkbay Grand Mall');
if (!mall) bad('geen Grand Mall'); else {
  const c = tally(mall), get = (k) => c[B[k]] || 0;
  out.mall = { verdiepingen: mall.floors, kassas: get('CASH_REGISTER'), koelwanden: get('FRIDGE'), groente: get('FRUIT_CRATE'), kledingrekken: get('CLOTHES_RACK'), paspoppen: get('MANNEQUIN'), tvwand: get('TV_ON'), fornuizen: get('STOVE'), kaartjesautomaten: get('TICKET'), stoelen: get('CHAIR') + get('CHAIR_RED') };
  // soorten winkels over alle units (zoals de generator ze kiest)
  const kinds = {};
  for (let fl = 0; fl < mall.floors; fl++) for (const side of [-1, 1]) for (let u = 0; u < Math.floor((mall.x1 - mall.x0) / 12); u++) { const k = W.mallUnitKind(mall, u, fl, side); kinds[k] = (kinds[k] || 0) + 1; }
  out.mall.soorten = kinds;
  if (mall.floors !== 6) bad('Grand Mall moet 6 lagen houden');
  for (const k of ['supermarkt', 'kleding', 'elektronica', 'restaurant', 'foodcourt', 'bioscoopfoyer']) if (!kinds[k]) bad('geen ' + k + ' in de Grand Mall');
  const m = out.mall;
  if (m.kassas < 300 || m.koelwanden < 50 || m.groente < 10 || m.kledingrekken < 50 || m.paspoppen < 10 || m.tvwand < 20 || m.fornuizen < 10 || m.kaartjesautomaten < 2 || m.stoelen < 200) bad('Grand Mall onvolledig: ' + JSON.stringify(m));
}

out.hotels = {};
for (const b of W.BLD.filter((q) => q.kind === 'hotel' && q.pool)) {
  const c = tally(b), get = (k) => c[B[k]] || 0;
  const kinds = new Set(); for (let fl = 1; fl < b.floors; fl++) for (let lx = 0; lx < b.x1 - b.x0; lx += 8) kinds.add(W.hotelRoomKind(b, lx, fl));
  const h = out.hotels[b.name] = { lagen: b.floors, bedden: get('BED'), twinbedden: get('BED_BLUE'), toiletten: get('TOILET'), douches: get('SHOWER_FLOOR'), baden: get('BATHTUB'), lounge: get('SOFA_LEATHER') + get('SOFA'), receptie: get('CASH_REGISTER'), soorten: [...kinds] };
  if (kinds.size < 3) bad(b.name + ': niet alle kamertypes');
  if (h.bedden < 10 || h.twinbedden < 4 || h.toiletten < 10 || h.baden < 2 || h.receptie < 1 || h.lounge < 4) bad(b.name + ': ' + JSON.stringify(h));
}
console.log(JSON.stringify(out, null, 1));
console.log(fail ? `Interieurs 19.0: ${fail} fout(en)` : 'Interieurs 19.0 (Grand Mall, hotels): alles in orde');
process.exit(fail ? 1 : 0);
