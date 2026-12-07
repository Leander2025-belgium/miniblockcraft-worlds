// TERRANOVA 19.0 — gebieden waar de herbruikbare realistische laag (js/realism/surface.js) actief is, per wereld.
// Rechthoeken in wereldcoördinaten [x0, x1) × [z0, z1). Klein houden: elk gebied kost geheugen en tekenwerk.
// Zonder import van de generator (game.js laadt dit statisch); tools/check-realism19.mjs controleert dat de
// boulevard overeenkomt met BOULEVARD in js/greenisland.js.
export const REGIONS_GREEN = [
  // Grand Shopping Boulevard (Munkbay): rijweg, tram, fietspad, stoepen en terrassen tot aan de gevels
  { name: 'Grand Shopping Boulevard', x0: 129240, x1: 131161, z0: 27906, z1: 27956 },
  // 19.0: rondom Munkbay Grand Central (stationsgebouw ± 60 m; in de hal zelf vervangt de laag niets: het dek ligt erboven)
  { name: 'Munkbay Grand Central stationsplein', x0: 130222, x1: 130779, z0: 27290, z1: 27710 },
];

// 19.0: Megatower City — Grand Boulevard (tegelkolom 40, rijen 30–38 en 42–45: de straatstrook met stoepen tussen de
// winkelgevels, js/shopping.js BLV) en het voorplein rondom de Megatower Galleria (js/shopping.js GAL; binnen in de
// galerij vervangt de laag niets: er ligt een dak boven). Megatower Plaza (39..41 × 39..41) heeft zijn eigen laag.
export const REGIONS_MEGA = [
  { name: 'Grand Boulevard (noord)', x0: 5120 + 40, x1: 5120 + 88, z0: 30 * 128, z1: 39 * 128 },
  { name: 'Grand Boulevard (zuid)', x0: 5120 + 40, x1: 5120 + 88, z0: 42 * 128, z1: 46 * 128 },
  { name: 'Megatower Galleria voorplein', x0: 5262 - 24, x1: 5262 + 228 + 24, z0: 5518 - 24, z1: 5518 + 228 + 24 },
];
