// TERRANOVA 19.0 — geluid: het gemurmel van mensen (js/soundscape.js placeBusy) klinkt nu ook op de drukke plekken van
// Greenisland (namen zoals de HUD ze toont, uit js/greenisland.js zoneName), en niet in de natuur.
import * as W from '../js/greenisland.js';
const { placeBusy } = await import('../js/soundscape.js');
const fails = [], ok = (c, m) => { if (!c) fails.push(m); }, R = {};
const mall = W.BLD.find((b) => b.name === 'Munkbay Grand Mall'), hotel = W.BLD.find((b) => b.kind === 'hotel' && b.pool);
const busy = { 'Grand Mall': [(mall.x0 + mall.x1) / 2, (mall.z0 + mall.z1) / 2], 'strandhotel': [(hotel.x0 + hotel.x1) / 2, (hotel.z0 + hotel.z1) / 2], 'Grand Central': [130500, 27500], 'boulevard': [130000, 27930] };
for (const [k, [x, z]] of Object.entries(busy)) { const n = W.zoneName(x, z); R[k] = n; ok(placeBusy(n) === 1, k + ': geen gemurmel bij "' + n + '"'); }
// rustige plekken: buitengebied
let quiet = 0, tried = 0;
for (let i = 0; i < 40; i++) { const x = 60000 + i * 1700, z = 60000 + (i % 7) * 2100, n = W.zoneName(x, z); tried++; if (!placeBusy(n)) quiet++; }
R.rustig = `${quiet}/${tried}`; ok(quiet >= tried * 0.7, 'gemurmel ook op te veel rustige plekken: ' + R.rustig);
ok(placeBusy('Megatower Galleria · niveau 2') === 1 && placeBusy('') === 0, 'oude plekken (Megatower) kloppen niet meer');
console.log(JSON.stringify(R));
if (fails.length) { console.log('FOUT:\n- ' + fails.join('\n- ')); process.exit(1); }
console.log('OK geluid 19.0 (drukke plekken Greenisland)');
