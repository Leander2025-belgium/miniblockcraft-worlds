// TERRANOVA 17.0 — controles zonder browser:
// - vier treinlijnen (HST, IC, S1, R) met elk eigen perronsporen; samen precies de 22 sporen, geen overlap; HST rijdt met
//   het hogesnelheidsmodel, de andere met het regiomodel; elke lijn staat op het vertrekbord met een spoor
// - stationshal: galerijen met winkels en restaurants (unieke namen), trappen, roltrappen en de panoramische lift
//   (liftblokken op hal- en galerijhoogte), stationsklok, fonteinen en bomen in de gegenereerde kolommen
// - winkelgedrag: bewoners zijn op een gewone dag echt in de winkels (nu en vandaag) en de galerijwinkels zijn bestemmingen
// - hyperloop: de capsule staat in het midden van de buis, met zijn deuren voor de openingen in de perronschermen
import { TRAIN_LINES, lineOfTrack, trainLine } from '../js/raillines.js';
import { centraalBoard } from '../js/megaplan.js';
import { HALL, GAL, GALLERY_SHOPS, HALL_SHOPS, HYPER, RAIL_Z, gcUpper, hyperPath } from '../js/grandcentral.js';
import { boulevardShops, galleriaShops } from '../js/shopping.js';
import { SHOP_KINDS } from '../js/shops.js';
import { B } from '../js/blocks.js';
import * as M from '../js/megacity.js';
import { Society, megaPlaces } from '../js/society.js';
const fails = [], ok = (c, m) => { if (!c) fails.push(m); }, R = {};
// treinlijnen
ok(TRAIN_LINES.length === 4 && ['HST', 'IC', 'S1', 'R'].every(id => TRAIN_LINES.some(L => L.id === id)), 'niet de vier lijnen HST, IC, S1, R');
const used = TRAIN_LINES.flatMap(L => [...L.tracks[0], ...L.tracks[1]]);
ok(used.length === 22 && new Set(used).size === 22 && used.every(t => t >= 1 && t <= 22), `sporen: ${used.length} gebruikt, ${new Set(used).size} verschillend`);
for (const L of TRAIN_LINES) { for (const t of L.tracks[0]) ok(t <= 11 && lineOfTrack(t) === L.id, `${L.id}: spoor ${t} hoort niet bij de lijn of de richting`); for (const t of L.tracks[1]) ok(t >= 12 && lineOfTrack(t) === L.id, `${L.id}: spoor ${t}`); }
ok(trainLine('HST').model === 'ice' && TRAIN_LINES.filter(L => L.id !== 'HST').every(L => L.model === 'regio'), 'model per lijn');
ok(Math.abs(TRAIN_LINES.reduce((a, L) => a + L.share, 0) - 1) < 1e-9, 'aandelen tellen niet op tot 1');
const board = centraalBoard(9.0), rows = board.split('\n');
for (const L of TRAIN_LINES) ok(rows.some(r => r.includes(L.id + ' ') && /spoor \d+/.test(r)), `${L.id} niet op het vertrekbord met spoor`);
R.bord = rows.filter(r => /spoor/.test(r)).slice(0, 8);
// winkelnamen (ook de galerijen) blijven uniek
const all = [...HALL_SHOPS.west, ...HALL_SHOPS.east, ...GALLERY_SHOPS.west, ...GALLERY_SHOPS.east, ...boulevardShops(), ...galleriaShops()].filter(S => !SHOP_KINDS[S.kind].dienst);
ok(new Set(all.map(S => S.name)).size === all.length, 'winkelnamen niet uniek met de galerijen erbij');
R.galerij = { west: GALLERY_SHOPS.west.length, oost: GALLERY_SHOPS.east.length, restaurants: GALLERY_SHOPS.east.filter(S => S.kind === 'restaurant').length };
ok(R.galerij.west >= 8 && R.galerij.oost >= 8 && R.galerij.restaurants >= 2, 'te weinig galerijwinkels of restaurants');
// gegenereerde kolommen van de hal
const col = (x, o) => { const c = new Uint16Array(400); gcUpper(x, RAIL_Z + o, c); return c; };
const F = HALL.floor, edge = 16 + GAL.w;
const lift = col(HALL.x0 + edge + 1, GAL.lift);
ok(lift[F] === B.ELEVATOR && lift[GAL.y] === B.ELEVATOR, 'panoramische lift: geen liftblok op hal- en galerijhoogte');
let esc = 0, stair = 0; for (let s = 0; s < 6; s++) { if (col(HALL.x0 + edge + 2, GAL.stairs[0] + s)[F + 1 + s] === B.ESCALATOR) esc++; if (col(HALL.x0 + edge + 1, GAL.stairs[0] + s)[F + 1 + s] === B.TILE) stair++; }
ok(esc === 6 && stair === 6, `galerijtrap ${stair}/6, roltrap ${esc}/6`);
ok(col(HALL.x0 + 18, 0)[GAL.y] && !col(HALL.x0 + 18, 0)[GAL.y + 1] && !col(HALL.x0 + 18, 0)[GAL.y + 2], 'galerijvloer niet beloopbaar');
let clock = 0; for (let cx = -4; cx <= 4; cx++) { const c = col(5184 + cx, -36); for (let y = F + 12; y <= F + 20; y++) if (c[y] === B.PANEL_WHITE || c[y] === B.PAINT_BLACK) clock++; }
ok(clock >= 20, 'stationsklok ontbreekt'); R.klokBlokken = clock;
let water = 0, leaves = 0; for (let dx = -5; dx <= 5; dx++) for (let dz = -5; dz <= 5; dz++) { const c = col(5184 - 21 + dx, 8 + dz); if (c[F + 1] === B.WATER) water++; }
for (let y = F + 6; y <= F + 11; y++) if (col(5184 - 44, -24)[y] === B.LEAVES || col(5184 - 45, -24)[y] === B.LEAVES) leaves++;
ok(water >= 30 && leaves >= 3, `fontein (${water}) of boom (${leaves}) ontbreekt`);
// winkelgedrag
const P = megaPlaces(M), S = new Society(P, { n: 12000 });
let nu = 0, vandaag = 0, winkels = 0, omzet = 0; const gal = new Set([...GALLERY_SHOPS.west, ...GALLERY_SHOPS.east].map(s => s.name));
let galBezoek = 0;
for (const n of S.shopIndex().keys()) { const c = S.shoppersAt(n, 17.5, 2); winkels++; nu += c.nu; vandaag += c.vandaag; omzet += c.omzet; if (gal.has(n)) galBezoek += c.vandaag; }
R.winkelgedrag = { winkelsMetVasteKlanten: winkels, nuInWinkel_1730: nu, bezoekenVandaag: vandaag, virtueleOmzetTot1730: omzet, galerijBezoeken: galBezoek };
ok(nu > 100 && vandaag > 1000 && galBezoek > 0, 'te weinig winkelbezoek: ' + JSON.stringify(R.winkelgedrag));
// personeel en klanten in de horeca (js/diners.js): stoelen en toonbanken uit de echte inrichting
{ const { dinerSpots, mealRush } = await import('../js/diners.js'); const D = dinerSpots();
  R.horeca = { stoelen: D.seats.length, personeelsplekken: D.staff.length, obers: D.waiters.length, drukte: [8, 10, 12.8, 16, 19.3, 23].map(h => +mealRush(h).toFixed(2)) };
  ok(D.seats.length >= 60 && D.staff.length >= 8 && D.waiters.length > 0, 'te weinig plaatsen voor klanten of personeel: ' + JSON.stringify(R.horeca));
  ok(mealRush(12.8) > mealRush(16) && mealRush(19.3) > mealRush(10), 'drukte volgt de maaltijden niet');
  const c = new Uint16Array(400); let fout = 0; for (const s of D.seats.slice(0, 40)) { c.fill(0); gcUpper(Math.floor(s.x), Math.floor(s.z), c); if (c[s.y] !== B.CHAIR) fout++; }
  ok(fout === 0, `${fout} klanten zitten niet op een stoel`); }
// relaties (fase 9): gezinnen met dezelfde familienaam die in het weekend samen op stap gaan, collega's die samen lunchen,
// stationsmedewerkers in Grand Central
{ const fam = S.people.filter(p => p.famR !== undefined && (!p.shift || !p.weekendWerk));
  let samen = 0, getest = 0; for (const p of fam.slice(0, 200)) { const head = S.people.find(q => q.gezin === p.gezin && q.famR === undefined); if (!head || (head.shift && head.weekendWerk)) continue; const a = S.plan(p, 6).find(q => q.act === 'vrije tijd'), b2 = S.plan(head, 6).find(q => q.act === 'vrije tijd'); if (!a || !b2) continue; getest++; if (a.at === b2.at && Math.abs(a.van - b2.van) < 1e-6 && p.naam.split(' ').slice(1).join(' ') === head.naam.split(' ').slice(1).join(' ')) samen++; }
  const lunchers = S.people.filter(p => p.lunch), groups = new Map(); for (const p of lunchers) { const k = p.work; if (!groups.has(k)) groups.set(k, new Set()); groups.get(k).add(p.lunch.name + '@' + p.lunchAt); }
  R.relaties = { gezinsleden: fam.length, weekendSamen: `${samen}/${getest}`, lunchers: lunchers.length, lunchgroepenMetEenPlekEnUur: [...groups.values()].filter(x => x.size === 1).length + '/' + groups.size, stationsmedewerkers: S.people.filter(p => p.job === 'station').length };
  ok(getest > 20 && samen === getest, 'gezinnen gaan niet samen op stap: ' + R.relaties.weekendSamen);
  ok(lunchers.length > 500 && [...groups.values()].every(x => x.size === 1), 'collega\'s lunchen niet samen');
  ok(R.relaties.stationsmedewerkers > 20, 'geen stationsmedewerkers'); }
// wildernis (fase 10): dorpen met huizen (deur, ramen, dak), grindwegen tussen dorpen, brug over water, uitkijktorens
{ const W = await import('../js/wildernis.js'); const V = [...W.villages().values()], Rd = W.roadsOf(), Tw = W.towers();
  const v = V[0], t = W.generateTile(Math.floor(v.x / 128), Math.floor(v.z / 128));
  let water = null; for (const [a, b] of Rd) { const L = Math.hypot(b.x - a.x, b.z - a.z); for (let s2 = 34; s2 <= L - 34 && !water; s2++) { const x = Math.floor(a.x + (b.x - a.x) * s2 / L), z = Math.floor(a.z + (b.z - a.z) * s2 / L); if (W.groundAt(x, z) < W.G) water = [x, z]; } if (water) break; }
  const tb = water ? W.generateTile(Math.floor(water[0] / 128), Math.floor(water[1] / 128)) : null;
  R.wildernis = { dorpen: V.length, wegen: Rd.length, torens: Tw.length, eersteDorp: v.name, huizen: t.stats.huizen, weg: t.stats.weg, brug: tb ? tb.stats.brug : 0, naam: W.zoneName(v.x + 3, v.z) };
  ok(V.length >= 10 && Rd.length >= 8 && Tw.length >= 10, 'wildernis: te weinig dorpen, wegen of torens ' + JSON.stringify(R.wildernis));
  ok(t.stats.huizen >= 6 && /^Dorp /.test(R.wildernis.naam), 'wildernis: dorp zonder huizen of naam');
  ok(!water || (tb && tb.stats.brug > 20), 'wildernis: geen brug waar een weg over water gaat'); }
// hyperloop: midden van de buis, deuren voor de schermopeningen
const P0 = hyperPath()[0];
R.hyperloop = { padZ: P0[2] - RAIL_Z, buisMidden: HYPER.A.o + 0.5, dok: HYPER.A.dock };
ok(P0[0] === HYPER.A.dock, 'pad begint niet aan het dok');
for (const dx of [-3.5, 3.5]) { const x = Math.floor(HYPER.A.dock + 0.5 + dx), c = new Uint16Array(400); gcUpper(x, RAIL_Z + HYPER.A.o + 2, c); ok(c[HYPER.y + 1] === 0 && c[HYPER.y + 2] === 0, `geen schermopening voor de deur op x ${x}`); }
console.log(JSON.stringify(R, null, 1));
if (fails.length) { console.log('FOUT:\n' + fails.join('\n')); process.exit(1); }
console.log('alles goed');
